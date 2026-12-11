#include "../includes/Client.hpp"
#include "../includes/stringTools.hpp"
#include <cstddef>
#include <map>
#include <string>



Client::Client(){
     state = READING_HEADERS;
     fd = -1;
     content_length = 0;
     body_received = 0;
     body_file_path = "";
     matched_server = NULL;
     cgi_info.cgi_pid = -1;
     cgi_info.cgi_out_fd = -1;
     cgi_info.cgi_in_fd = -1;
     cgi_info.cgi_exit_status = 1;
     cgi_info.close_after_response = false;
     cgi_info.stdin_closed = true;
     cgi_info.stdout_closed = true;
     cgi_info.child_done = true;
     cgi_info.write_buffer = NULL;
     cgi_info.cgi_eof = true;
     cgi_info.cgi_time_out = 0;
     response_sent = 0;
     close_after_response = false;
     is_chunk = false;
     chunk_info.chunk_buffer.clear();
     chunk_info.chunk_received = 0;
     chunk_info.chunk_size = 0;
     chunk_info.state = CHUNK_SIZE;
    }

void Client::reset_request_fields()
{
    method.clear();
    target.clear();
    http_version.clear();
    important_headers.clear();
    body_file_path.clear();
    content_length = 0;
    body_received = 0;
    cgi_info.cgi_buffer.clear();
    if (cgi_info.write_buffer)
    {
        if (cgi_info.write_buffer->is_open())
            cgi_info.write_buffer->close();
        delete cgi_info.write_buffer;
        cgi_info.write_buffer = NULL;
    }
    is_chunk = false;
    chunk_info.chunk_buffer.clear();
    chunk_info.chunk_received = 0;
    chunk_info.chunk_size = 0;
    chunk_info.state = CHUNK_SIZE;
    state = READING_HEADERS;
}
void Client::remaining_to_file(std::size_t body_offset){
    if (request_buffer.size() > body_offset)
    {
        std::size_t available = request_buffer.size() - body_offset;
        std::size_t remaining = (content_length > body_received) ? (content_length - body_received) : 0;
        std::size_t to_write = (available < remaining) ? available : remaining;
        if (to_write > 0 && !data_to_file(request_buffer.data() + body_offset, to_write))
        {
            state = DONE;
            return;
        }
    }

}

void Client::parse_header(char buffer[BUFFER_SIZE], int size){
    request_buffer.append(buffer, static_cast<size_t>(size));

    std::size_t header_end = request_buffer.find("\r\n\r\n");
    if (header_end == std::string::npos)
        return;

    std::string headers_block = request_buffer.substr(0, header_end);
    if (!parse_headers_block(headers_block))
    {
        queue_response(400, build_error_body(400), "text/html", "");
        return;
    }
    if (!matched_server)
        get_server_block();

    size_t max_body_size = effective_max_body_size();
    if (max_body_size != 0 && content_length > max_body_size)
    {
        queue_response(413, build_error_body(413), "text/html", "");
        return;
    }
    std::string body_part = request_buffer.substr(header_end + 4);
    if (is_chunk)
    {
        chunk_info.chunk_buffer.append(body_part);
        process_chunked_body();
        if (state == READING_HEADERS)
            state = READING_BODY;
    }
    else
    {

        remaining_to_file(header_end + 4);

        if (content_length > body_received)
            state = READING_BODY;
        else
            state = PROCESSING;
    }

    request_buffer.clear();
}

void Client::process_chunked_body()
{
    while (true)
    {
        // ======================
        // READ CHUNK SIZE
        // ======================
        if (chunk_info.state == CHUNK_SIZE)
        {
            size_t pos = chunk_info.chunk_buffer.find("\r\n");
            if (pos == std::string::npos)
                return;  // wait for more data

            std::string size_str = chunk_info.chunk_buffer.substr(0, pos);

            // Ignore chunk extensions (after ';')
            size_t semicolon = size_str.find(';');
            if (semicolon != std::string::npos)
                size_str = size_str.substr(0, semicolon);

            if (size_str.empty())
            {
                queue_response(400, build_error_body(400), "text/html", "");
                return;
            }

            // Parse hexadecimal chunk size
            std::istringstream iss(size_str);
            iss >> std::hex >> chunk_info.chunk_size;
            if (iss.fail())
            {
                queue_response(400, build_error_body(400), "text/html", "");
                return;
            }

            // Reject extra trailing characters
            char trailing = 0;
            if (iss >> trailing)
            {
                std::cout << "Trailing data after chunk size: " << trailing << std::endl;
                queue_response(400, build_error_body(400), "text/html", "");
                return;
            }

            // Remove chunk size line + CRLF
            chunk_info.chunk_buffer.erase(0, pos + 2);

            if (chunk_info.chunk_size == 0)
            {
                chunk_info.state = CHUNK_DONE;  // final chunk
            }
            else
            {
                chunk_info.state = CHUNK_DATA;  // next: read chunk data
            }
        }

        // ======================
        // READ CHUNK DATA
        // ======================
        if (chunk_info.state == CHUNK_DATA)
        {
            if (chunk_info.chunk_buffer.size() < chunk_info.chunk_size)
                return;  // wait for more data

            // Check against max_body_size
            size_t max_body_size = effective_max_body_size();
            if (max_body_size != 0 && body_received + chunk_info.chunk_size > max_body_size)
            {
                std::cout << "Chunk size exceeds max body size limit." << std::endl;
                queue_response(413, build_error_body(413), "text/html", "");
                return;
            }

            // Write chunk data
            if (!data_to_file(chunk_info.chunk_buffer.data(), chunk_info.chunk_size))
            {
                
                queue_response(500, build_error_body(500), "text/html", "");
                return;
            }

            // Remove written data from buffer
            chunk_info.chunk_buffer.erase(0, chunk_info.chunk_size);

            // Expect CRLF after chunk data
            chunk_info.state = CHUNK_CRLF;
        }

        // ======================
        // VERIFY CRLF AFTER DATA
        // ======================
        if (chunk_info.state == CHUNK_CRLF)
        {
            if (chunk_info.chunk_buffer.size() < 2)
                return;  // wait for more data

            if (chunk_info.chunk_buffer.compare(0, 2, "\r\n") != 0)
            {
                queue_response(400, build_error_body(400), "text/html", "");
                return;
            }

            // Remove CRLF and go to next chunk
            chunk_info.chunk_buffer.erase(0, 2);
            chunk_info.state = CHUNK_SIZE;
        }

        // ======================
        // FINAL CHUNK
        // ======================
        if (chunk_info.state == CHUNK_DONE)
        {
            // Optionally consume final CRLF if present
            if (chunk_info.chunk_buffer.size() >= 2 &&
                chunk_info.chunk_buffer.compare(0, 2, "\r\n") == 0)
            {
                chunk_info.chunk_buffer.erase(0, 2);
            }

            state = PROCESSING;
            return;  // finished processing chunked body
        }
    }
}

size_t Client::effective_max_body_size() const
{
    if (!matched_server)
        return 0;

    std::string path_only = sanitize_uri_path(stringTools::strip_query(target));
    const location *loc = find_best_location(path_only);
    if (loc)
        return loc->max_body_size;
    return matched_server->max_body_size;
}
            

void Client::read_body(char buffer[BUFFER_SIZE], int size){
    if (is_chunk)
    {
        chunk_info.chunk_buffer.append(buffer, size);
        process_chunked_body();
        return ;
    }
    std::size_t remaining = (content_length > body_received) ? (content_length - body_received) : 0;
    std::size_t to_write = (static_cast<size_t>(size) < remaining) ? static_cast<size_t>(size) : remaining;

    if (to_write > 0 && !data_to_file(buffer, to_write))
    {
  
        queue_response(500, build_error_body(500), "text/html", "");
        return;
    }
    if (body_received >= content_length)
        state = PROCESSING;
}

bool Client::parse_request_line(const std::string &line)
{
    std::istringstream iss(line);

    if (!(iss >> method >> target >> http_version))
        return false;
    std::string extra;
    if (iss >> extra)
        return false;

    return !method.empty() && !target.empty() && !http_version.empty();
}

bool Client::parse_headers_block(const std::string &headers_block)
{
    reset_request_fields();

    std::size_t line_end = headers_block.find("\r\n");
    std::string request_line = headers_block.substr(0, line_end);
    if (!parse_request_line(request_line))
        return false;

    std::size_t cursor = (line_end == std::string::npos) ? headers_block.size() : line_end + 2;
    while (cursor < headers_block.size())
    {
        std::size_t next = headers_block.find("\r\n", cursor);
        std::string line;
        if (next == std::string::npos)
            line = headers_block.substr(cursor);
        else
            line = headers_block.substr(cursor, next - cursor);

        if (!line.empty())
        {
            std::size_t sep = line.find(':');
            if (sep == std::string::npos)
                return false;

            std::string key = stringTools::trim_http_space(line.substr(0, sep));
            std::string val = stringTools::trim_http_space(line.substr(sep + 1));
            if (key.empty())
                return false;
            important_headers[key] = val;
        }
        if (next == std::string::npos)
            break;
        cursor = next + 2;
    }

    std::map<std::string, std::string>::iterator it = important_headers.find("Content-Length");
    if (it != important_headers.end())
    {
        std::istringstream n(it->second);
        n >> content_length;
        if (n.fail())
            return false;
        char trailing = 0;
        if (n >> trailing)
            return false;
    }

    it = important_headers.find( "Transfer-Encoding");
    if (it != important_headers.end() && it->second == "chunked")
    {
        is_chunk = true;
        content_length = 0;
    }

    parse_cookie_header();

    return true;
}


void Client::parse_cookie_header()
{
    request_cookies.clear();
    std::string raw;
    for (std::map<std::string, std::string>::const_iterator it = important_headers.begin();
         it != important_headers.end(); ++it)
    {
        std::string k = it->first;
        for (std::size_t i = 0; i < k.size(); ++i)
            k[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(k[i])));
        if (k == "cookie")
        {
            raw = it->second;
            break;
        }
    }
    if (raw.empty())
        return;
    std::size_t pos = 0;
    while (pos < raw.size())
    {
        std::size_t semi = raw.find(';', pos);
        std::string pair = stringTools::trim_http_space(
            raw.substr(pos, (semi == std::string::npos) ? std::string::npos : semi - pos));
        if (semi == std::string::npos)
            pos = raw.size();
        else
            pos = semi + 1;
        if (pair.empty())
            continue;
        std::size_t eq = pair.find('=');
        if (eq == std::string::npos)
            continue;
        std::string name = stringTools::trim_http_space(pair.substr(0, eq));
        std::string val = stringTools::trim_http_space(pair.substr(eq + 1));
        if (!name.empty())
            request_cookies[name] = val;
    }
}

std::string Client::get_cookie(const std::string &name) const
{
    std::map<std::string, std::string>::const_iterator it = request_cookies.find(name);
    if (it != request_cookies.end())
        return it->second;
    return "";
}

void Client::add_set_cookie(const std::string &name, const std::string &value, const std::string &attrs)
{
    std::ostringstream line;
    line << name << "=" << value;
    if (!attrs.empty())
        line << "; " << attrs;
    response_set_cookie_headers.push_back(line.str());
}



bool Client::data_to_file(const char *data, size_t len)
{
    if (content_length == 0 && !is_chunk)
        return true;

    
    create_dir("www/uploads");

    if (body_file_path.empty())
    {
        std::ostringstream filename;
        filename << "www/uploads/body_" << std::time(NULL) << "_" << fd << ".bin";
        body_file_path = filename.str();
    }

    std::ios_base::openmode mode = std::ios::binary;
    if (body_received > 0)
        mode = std::ios::binary | std::ios::app;

    std::ofstream out(body_file_path.c_str(), mode);
    if (!out.is_open())
        return false;
    out.write(data, static_cast<std::streamsize>(len));
    if (!out.good())
        return false;


    body_received += len;
    return true;
}

void Client::finalize_request_cleanup()
{
    if (!body_file_path.empty())
    {
        std::remove(body_file_path.c_str());
        body_file_path.clear();
    }
    reset_request_fields();
}

void Client::treat_data(char buffer[BUFFER_SIZE], int size){

    if (state == READING_HEADERS)
    {
        parse_header(buffer, size);
    }
    else if (state == READING_BODY)
        read_body(buffer, size);
    if (state == PROCESSING)
        build_response(); 
    
    if (state == DONE)
    {
        if (!body_file_path.empty())
        {
            std::remove(body_file_path.c_str());
            body_file_path.clear();
        }
        reset_request_fields();
    }
}
