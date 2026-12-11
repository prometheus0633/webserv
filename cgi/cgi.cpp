#include "../includes/Client.hpp"
#include "../includes/stringTools.hpp"
#include <cstddef>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static std::string cgi_header_name_lower(const std::string &line)
{
    std::size_t sep = line.find(':');
    if (sep == std::string::npos)
        return "";
    std::string name = stringTools::trim_http_space(line.substr(0, sep));
    for (std::size_t i = 0; i < name.size(); ++i)
        name[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(name[i])));
    return name;
}

static std::string cgi_header_value(const std::string &line)
{
    std::size_t sep = line.find(':');
    if (sep == std::string::npos)
        return "";
    return stringTools::trim_http_space(line.substr(sep + 1));
}

static void append_forwarded_cgi_header(std::ostringstream &headers, const std::string &line)
{
    if (line.empty() || line.find(':') == std::string::npos)
        return;
    headers << line << "\r\n";
}

void Client::get_cgi_environment(
    const std::string &script_path,const std::string &query,std::vector<std::string> &env_strings)
{
    env_strings.clear();

    env_strings.push_back("GATEWAY_INTERFACE=CGI/1.1");
    env_strings.push_back("SERVER_SOFTWARE=webserv/1.0");
    
    env_strings.push_back("REQUEST_METHOD=" + method);
    env_strings.push_back("QUERY_STRING=" + query);
    
    env_strings.push_back("SCRIPT_FILENAME=" + script_path);
    env_strings.push_back("SCRIPT_NAME=" + stringTools::strip_query(target));
    
    env_strings.push_back("REQUEST_URI=" + target);
    env_strings.push_back("SERVER_PROTOCOL=" + http_version);
    
    env_strings.push_back("SERVER_NAME=localhost");
    
    env_strings.push_back("REDIRECT_STATUS=200");

    if (method == "POST")
    {
        size_t cgi_content_length = content_length;

        if (is_chunk)
            cgi_content_length = body_received;

        std::ostringstream cl;
        cl << cgi_content_length;

        env_strings.push_back("CONTENT_LENGTH=" + cl.str());

        std::map<std::string, std::string>::const_iterator ct =
            important_headers.find("content-type");

        env_strings.push_back(
            "CONTENT_TYPE=" +
            (ct == important_headers.end() ? "" : ct->second));
    }

    for (std::map<std::string, std::string>::const_iterator it =
            important_headers.begin();
         it != important_headers.end();
         ++it)
    {
        std::string key = it->first;

        for (std::size_t i = 0; i < key.size(); ++i)
        {
            key[i] = static_cast<char>(
                std::tolower(static_cast<unsigned char>(key[i])));
        }

        if (key == "content-type" || key == "content-length")
            continue;

        for (std::size_t i = 0; i < key.size(); ++i)
        {
            if (key[i] == '-')
                key[i] = '_';
            else
                key[i] = static_cast<char>(
                    std::toupper(static_cast<unsigned char>(key[i])));
        }

        env_strings.push_back("HTTP_" + key + "=" + it->second);
    }
}

static std::string resolve_candidate_executable_path(const std::string &program)
{
    if (program.empty())
        return "";

    if (program.find('/') != std::string::npos)
        return program;

    const char *path_env = std::getenv("PATH");
    if (!path_env)
        return program;

    std::string paths(path_env);
    std::size_t start = 0;

    while (start <= paths.size())
    {
        std::size_t end = paths.find(':', start);

        std::string dir = paths.substr(start,(end == std::string::npos) ? std::string::npos : end - start);
        if (dir.empty())
            dir = ".";

        std::string candidate = dir;

        if (!candidate.empty() &&
            candidate[candidate.size() - 1] != '/')
            candidate += '/';

        candidate += program;

        if (access(candidate.c_str(), X_OK) == 0)
            return candidate;

        if (end == std::string::npos)
            break;

        start = end + 1;
    }

    return program;
}

static std::string resolve_executable_path(const std::string &programs)
{
    std::size_t start = 0;
    std::string first;

    while (start <= programs.size())
    {
        std::size_t end = programs.find('|', start);

        std::string program = programs.substr(
            start,
            (end == std::string::npos)
                ? std::string::npos
                : end - start
        );

        if (first.empty())
            first = program;

        std::string resolved =
            resolve_candidate_executable_path(program);

        if (!resolved.empty() &&
            access(resolved.c_str(), X_OK) == 0)
            return resolved;

        if (end == std::string::npos)
            break;

        start = end + 1;
    }

    return resolve_candidate_executable_path(
        first.empty() ? programs : first
    );
}


bool Client::execute_cgi(const std::string &cgi_path, const std::string &script_path, const std::string &query, bool direct_exec)
{
    std::string resolved_cgi_path = resolve_executable_path(direct_exec ? script_path : cgi_path);
    int inpipe[2];
    int outpipe[2];

    if (pipe(inpipe) < 0)
        return false;
    if (pipe(outpipe) < 0)
    {
        close_pipe(inpipe);
        return false;
    }

    pid_t pid = fork();
    if (pid < 0)
    {
        close_pipe(inpipe);
        close_pipe(outpipe);
        return false;
    }

    if (pid == 0)
    {
        if (dup2(inpipe[0], STDIN_FILENO) < 0 ||
            dup2(outpipe[1], STDOUT_FILENO) < 0)
                exit(1);
        close_pipe(inpipe);
        close_pipe(outpipe);

        std::vector<std::string> env_strings;
        get_cgi_environment(script_path, query, env_strings);
        std::vector<char*> envp;
        for (std::size_t i = 0; i < env_strings.size(); ++i)
            envp.push_back(const_cast<char*>(env_strings[i].c_str()));
        envp.push_back(NULL);

        char *argv_with_interpreter[] = {
            const_cast<char*>(resolved_cgi_path.c_str()),
            const_cast<char*>(script_path.c_str()),
            NULL
        };
        char *argv_direct[] = {
            const_cast<char*>(script_path.c_str()),
            NULL
        };
        char **argv = direct_exec ? argv_direct : argv_with_interpreter;

        if (execve(resolved_cgi_path.c_str(), argv, &envp[0] ) < 0)
            perror("execve");
        _exit(1);
    }

    close(inpipe[0]);
    close(outpipe[1]);

    cgi_info.cgi_eof = true;
    cgi_info.cgi_buffer.clear();
    if (cgi_info.write_buffer)
    {
        if (cgi_info.write_buffer->is_open())
            cgi_info.write_buffer->close();
        delete cgi_info.write_buffer;
        cgi_info.write_buffer = NULL;
    }
    if (method == "POST" && !body_file_path.empty())
    {
        cgi_info.write_buffer = new std::ifstream(body_file_path.c_str(), std::ios::binary);
        if (cgi_info.write_buffer->is_open())
            cgi_info.cgi_eof = false;
        else
        {
            delete cgi_info.write_buffer;
            cgi_info.write_buffer = NULL;
        }
    }
    set_non_blocking(outpipe[0]);
    cgi_info.cgi_out_fd = outpipe[0];
    cgi_info.cgi_pid = pid;
    cgi_info.cgi_in_fd = -1;
    cgi_info.stdin_closed = true;
    cgi_info.stdout_closed = false;
    cgi_info.child_done = false;
    if (!cgi_info.cgi_eof)
    {
        set_non_blocking(inpipe[1]);
        cgi_info.cgi_in_fd = inpipe[1];
        cgi_info.stdin_closed = false;
    }
    else
        close(inpipe[1]);

    cgi_info.cgi_exit_status = 1;
    cgi_info.cgi_time_out = static_cast<int>(std::time(NULL)) + 300;
    state = CGI_WAIT;
    return true;
}   

void Client::handle_cgi_event(uint32_t event)
{
    if (cgi_info.cgi_out_fd < 0 && cgi_info.cgi_in_fd < 0)
            return;

        // ======================
        // WRITE TO CGI (stdin)
        // ======================
    if (cgi_info.cgi_in_fd >= 0 &&
        (event & (EPOLLOUT | EPOLLHUP | EPOLLERR)))
    {
        // If pipe is broken or errored → stop writing immediately
        if (event & (EPOLLHUP | EPOLLERR))
        {
            close(cgi_info.cgi_in_fd);
            cgi_info.cgi_in_fd = -1;
            cgi_info.stdin_closed = true;
        }
        else
        {
            char buf[4096];

            while (true){

                // Load data from file if not EOF
                if (!cgi_info.cgi_eof)
                {
                    cgi_info.write_buffer->read(buf, sizeof(buf));
                    std::streamsize n = cgi_info.write_buffer->gcount();

                    if (n > 0)
                    {
                        ssize_t w = write(cgi_info.cgi_in_fd, buf, (size_t)n);

                        if (w > 0)
                        {
                            if (w < n)
                            {
                                // partial write → rewind remaining bytes
                                if (cgi_info.write_buffer && cgi_info.write_buffer->is_open())
                                    cgi_info.write_buffer->seekg(w - n, std::ios::cur);
                                break;
                            }
                        }
                        else if (w < 0)
                        {
                            if (cgi_info.write_buffer && cgi_info.write_buffer->is_open())
                                cgi_info.write_buffer->seekg(-n, std::ios::cur);
                            
                            break; 
                        }
                        else
                        {
                            // w == 0 → treat like blocked
                            if (cgi_info.write_buffer && cgi_info.write_buffer->is_open())
                                cgi_info.write_buffer->seekg(-n, std::ios::cur);
                            break;
                        }
                    }

                    // EOF reached
                    if (n == 0)
                        cgi_info.cgi_eof = true;
                }

                // If EOF → close stdin to signal CGI
                if (cgi_info.cgi_eof)
                {
                    if (cgi_info.write_buffer)
                    {
                        if (cgi_info.write_buffer->is_open())
                            cgi_info.write_buffer->close();
                        delete cgi_info.write_buffer;
                        cgi_info.write_buffer = NULL;
                    }

                    close(cgi_info.cgi_in_fd);
                    cgi_info.cgi_in_fd = -1;
                    cgi_info.stdin_closed = true;
                    break;
                }
            }
        }
    }

    // ======================
    // READ FROM CGI (stdout)
    // ======================
    if (cgi_info.cgi_out_fd >= 0 &&
        (event & (EPOLLIN | EPOLLHUP | EPOLLERR)))
    {
        char buf[4096];

        while (true)
        {
            ssize_t r = read(cgi_info.cgi_out_fd, buf, sizeof(buf));

            if (r > 0)
                cgi_info.cgi_buffer.append(buf, (size_t)r);

            else if (r == 0)
            {
                close(cgi_info.cgi_out_fd);
                cgi_info.cgi_out_fd = -1;
                cgi_info.stdout_closed = true;
                break;
            }
            else  // need a better cleanup ...
                break;
        }
    }

    // ======================
    // CHILD PROCESS STATUS
    // ======================
    if (!cgi_info.child_done && cgi_info.cgi_pid > 0)
    {
        int status = 0;
        pid_t w = waitpid(cgi_info.cgi_pid, &status, WNOHANG);

        if (w == cgi_info.cgi_pid)
        {
            cgi_info.child_done = true;
            cgi_info.cgi_exit_status =
                (WIFEXITED(status) ? WEXITSTATUS(status) : 1);
            cgi_info.cgi_pid = -1;
        }
        else if (w < 0 && errno == ECHILD)
        {
            cgi_info.child_done = true;
            cgi_info.cgi_pid = -1;
        }
    }

    // ======================
    // FINAL COMPLETION
    // ======================
    if (!cgi_info.child_done &&
        cgi_info.cgi_pid > 0 &&
        cgi_info.stdout_closed &&
        (method != "POST" || cgi_info.stdin_closed))
    {
        int status = 0;
        pid_t w = waitpid(cgi_info.cgi_pid, &status, 0);
        if (w == cgi_info.cgi_pid)
        {
            cgi_info.child_done = true;
            cgi_info.cgi_exit_status =
                (WIFEXITED(status) ? WEXITSTATUS(status) : 1);
            cgi_info.cgi_pid = -1;
        }
    }

    bool done =
        cgi_info.child_done &&
        cgi_info.stdout_closed &&
        (method != "POST" || cgi_info.stdin_closed);

    if (!done)
        return;

    if (cgi_info.cgi_out_fd >= 0)
    {
        close(cgi_info.cgi_out_fd);
        cgi_info.cgi_out_fd = -1;
    }

    if (cgi_info.cgi_exit_status != 0)
    {
        queue_response(502, build_error_body(502), "text/html", "");
        return;
    }

    // strip CGI headers
    int status_code = 200;
    std::string content_type = "text/html";
    std::string response_body = cgi_info.cgi_buffer;
    std::ostringstream extra_headers;

    std::size_t pos = cgi_info.cgi_buffer.find("\r\n\r\n");
    std::size_t separator_len = 4;
    if (pos == std::string::npos)
    {
        pos = cgi_info.cgi_buffer.find("\n\n");
        separator_len = 2;
    }

    if (pos != std::string::npos)
    {
        std::string headers_block = cgi_info.cgi_buffer.substr(0, pos);
        response_body = cgi_info.cgi_buffer.substr(pos + separator_len);

        std::size_t cursor = 0;
        while (cursor <= headers_block.size())
        {
            std::size_t next = headers_block.find('\n', cursor);
            std::string line = headers_block.substr(cursor,
                next == std::string::npos ? std::string::npos : next - cursor);
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.erase(line.size() - 1);

            std::string lower_name = cgi_header_name_lower(line);
            if (lower_name == "status")
            {
                std::istringstream status_stream(cgi_header_value(line));
                int parsed_status = 0;
                status_stream >> parsed_status;
                if (parsed_status >= 100 && parsed_status <= 599)
                    status_code = parsed_status;
            }
            else if (lower_name == "content-type")
                content_type = cgi_header_value(line);
            else if (lower_name == "set-cookie")
                response_set_cookie_headers.push_back(cgi_header_value(line));
            else if (!lower_name.empty())
                append_forwarded_cgi_header(extra_headers, line);

            if (next == std::string::npos)
                break;
            cursor = next + 1;
        }
    }

    queue_response(status_code, response_body, content_type, extra_headers.str());
}
