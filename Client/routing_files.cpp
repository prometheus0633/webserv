#include "../includes/Client.hpp"
#include "../includes/stringTools.hpp"
#include "../includes/fileMgmnt.hpp"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <ios>
#include <iterator>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>


std::string Client::resolve_error_page_path(int status_code) const
{
    if (matched_server)
    {
        std::map<int, std::string>::const_iterator it = matched_server->error.find(status_code);
        if (it != matched_server->error.end())
        {
            std::string path = it->second;
            if (!path.empty() && path[0] == '/')
            {
                std::string root = matched_server->root;
                if (!root.empty() && root[root.size() - 1] == '/')
                    root.erase(root.size() - 1);
                return root + path;
            }
            return path;
        }
    }
    std::ostringstream fallback;
    fallback << "www/errors/" << status_code << ".html";
    if (file_exists(fallback.str().c_str()))
        return fallback.str();
    return "";
}

std::string Client::build_error_body(int status_code) const
{
    std::string body;
    std::string file = resolve_error_page_path(status_code);
    if (!file.empty() && readWholeFile(body, file))
        return body;

    std::ostringstream fallback;
    fallback << "www/errors/" << status_code << ".html";
    if (read_file_content(fallback.str(), body))
        return body;

    std::ostringstream out;
    out << "<html><body><h1>" << status_code << " " << status_text(status_code)
        << "</h1></body></html>";
    return out.str();
}

// GETTING THE PATH



void Client::get_server_block() {

    std::string host_name = extract_host_name();
    if (!host_name.empty())
    {
        for (std::size_t i = 0; i < sers->size(); ++i)
        {
            server *candidate = (*sers)[i];
            for (std::size_t j = 0; j < candidate->name.size(); ++j)
            {
                if (candidate->name[j] == host_name)
                {
                    matched_server = candidate;
                    return;
                }
            }
        }
    }
    matched_server = (*sers)[0];


}

std::string Client::extract_host_name() const
{
    std::map<std::string, std::string>::const_iterator it = important_headers.find("Host");
    if (it == important_headers.end())
        return "";

    std::string host = stringTools::trim_http_space(it->second);
    if (host.empty())
        return "";

    if (host[0] == '[')
    {
        std::size_t closing = host.find(']');
        if (closing != std::string::npos)
            return host.substr(0, closing + 1);
        return host;
    }

    std::size_t colon = host.find(':');
    if (colon != std::string::npos)
        host = host.substr(0, colon);
    return host;
}

bool Client::is_method_allowed(const location &loc) const
{
    if (loc.allowed_methods.empty())
        return true;
    for (std::size_t i = 0; i < loc.allowed_methods.size(); ++i)
    {
        if (loc.allowed_methods[i] == method)
            return true;
    }
    return false;
}

bool Client::location_matches(const std::string &path, const std::string &location_path) const
{
    if (location_path.empty() || path.empty())
        return false;
    if (location_path == "/")
        return true;

    std::string loc = location_path;
    while (loc.size() > 1 && loc[loc.size() - 1] == '/')
        loc.erase(loc.size() - 1);

    if (path == loc)
        return true;
    if (path.size() > loc.size() && path.compare(0, loc.size(), loc) == 0 && path[loc.size()] == '/')
        return true;
    return false;
}


std::string Client::build_autoindex_page(const std::string &fs_path, const std::string &request_path) const
{
    DIR *dir = opendir(fs_path.c_str());
    if (!dir)
        return "";

    std::ostringstream html;
    html << "<html><head><title>Index of " << stringTools::html_escape(request_path)
         << "</title></head><body><h1>Index of " << stringTools::html_escape(request_path) << "</h1><ul>";

    struct dirent *entry = NULL;
    while ((entry = readdir(dir)) != NULL)
    {
        std::string name(entry->d_name);
        std::cout << name << std::endl;
        if (name == "." || name == "..")
            continue;
        std::string href = request_path;
        if (href.empty())
            href = "/";
        if (href[href.size() - 1] != '/')
            href += "/";
        href += name;
        html << "<li><a href=\"" << stringTools::html_escape(href) << "\">" << stringTools::html_escape(name) << "</a></li>";
    }

    closedir(dir);
    html << "</ul></body></html>";
    return html.str();
}

const location* Client::find_best_location(const std::string &sanitized_path) const
{
    const location *best = NULL;
    std::size_t best_len = 0;
    for (std::size_t i = 0; i < matched_server->locations.size(); ++i)
    {
        const location &loc = matched_server->locations[i];
        if (!location_matches(sanitized_path, loc.path))
            continue;
        if (loc.path.size() > best_len)
        {
            best = &loc;
            best_len = loc.path.size();
        }
    }
    return best;
}


bool Client::dir_listening(const location* loc, std::string& filesystem_path,  std::string& path_only)
{
    if (!file_exists(filesystem_path.c_str()))
    {
        queue_response(404, build_error_body(404), "text/html", "");
        return true;
    }
    if (isDirectory(filesystem_path.c_str()))
    {
        const std::vector<std::string> &indexes = !loc->index.empty() ? loc->index : matched_server->index;
        bool found_index = false;
        for (std::size_t i = 0; i < indexes.size(); ++i)
        {
            std::string candidate = filesystem_path;
            if (!candidate.empty() && candidate[candidate.size() - 1] != '/')
                candidate += "/";
            candidate += indexes[i];
            if (file_exists(candidate.c_str()) && !isDirectory(candidate.c_str()))
            {
                filesystem_path = candidate;
                found_index = true;
                break;
            }
        }
        if (!found_index)
        {
            if (!loc->autoindex)
            {
                queue_response(403, build_error_body(403), "text/html", "");
                return true;
            }
            std::string body = build_autoindex_page(filesystem_path, path_only);
            if (body.empty())
            {
                queue_response(500, build_error_body(500), "text/html", "");
                return true;
            }
            queue_response(200, body, "text/html", "");
            return true;
        }
    }
    return false;
}

// main function for routing files and make em ready for sending response ...
void Client::build_response(){ 

    if (!matched_server)
        get_server_block();
    if (!matched_server)
    {
        queue_response(500, build_error_body(500), "text/html", "");
        return;
    }
    std::string path_only = sanitize_uri_path(stringTools::strip_query(target));
    const location *loc = find_best_location(path_only);
    if (!loc)
    {
        queue_response(404, build_error_body(404), "text/html", "");
        return;
    }
    if (!is_method_allowed(*loc))
    {
        queue_response(405, build_error_body(405), "text/html", "");
        return;
    }

    // handle redirection:
    if (!loc->redirect_target.empty())
    {
        std::string target = loc->redirect_target;
    
        // normalize relative redirects
        if (target.find("http://") != 0 &&
            target.find("https://") != 0 &&
            target[0] != '/')
        {
            target = "/" + target;
        }
    
        // enforce valid HTTP redirect code
        int code = loc->redirect_code;
        if (code < 300 || code > 399)
            code = 302;
    
        std::string headers;
        headers += "Location: " + target + "\r\n";
    
        queue_response(code, "", "", headers);
        return ;
    }

    std::string location_root = loc->root.empty() ? matched_server->root : loc->root;
    std::string relative = path_only;
    if (relative.compare(0, loc->path.size(), loc->path) == 0)
        relative = relative.substr(loc->path.size());
    if (!relative.empty() && relative[0] != '/')
        relative.insert(relative.begin(), '/');

    std::string filesystem_path = location_root;
    if (!filesystem_path.empty() && filesystem_path[filesystem_path.size() - 1] == '/' &&
        !relative.empty() && relative[0] == '/')
        filesystem_path.erase(filesystem_path.size() - 1);
    filesystem_path += relative;
    if (filesystem_path.empty())
        filesystem_path = location_root;

        
    // checking for cgi :
    if (handle_cgi(loc, filesystem_path))
        return ;
    if (method == "POST" && loc->upload_enable)
    {
        std::string saved_path;
        int upload_error_code = 500;
        std::string upload_error_message = "Upload failed.";
        if (!save_uploaded_file(*loc, saved_path, upload_error_code, upload_error_message))
        {
            queue_response(upload_error_code, upload_error_message + "\n", "text/plain", "");
            return;
        }
        queue_response(201, "Uploaded to: " + saved_path + "\n", "text/plain", "");
        return;
    }

    if (method == "GET" && loc->upload_enable && !loc->upload_store.empty() && !file_exists(filesystem_path.c_str()))
    {
        std::string upload_root = compute_upload_storage_root(matched_server, *loc);
        std::string rel = relative;
        if (rel.empty() || rel == "/")
            rel.clear();
        else if (rel[0] == '/')
            rel.erase(rel.begin());
        if (!rel.empty())
        {
            std::string upload_candidate = upload_root + "/" + rel;
            if (file_exists(upload_candidate.c_str()) && !isDirectory(upload_candidate.c_str()))
                filesystem_path = upload_candidate;
        }
    }

    // checking for autoindexing and directory listening :
    if (dir_listening(loc, filesystem_path, path_only))
        return ;
    if (method == "DELETE")
    {
        if (std::remove(filesystem_path.c_str()) == 0)
            queue_response(200, "", "", "");
        else
            queue_response(403, build_error_body(403), "text/html", "");
        return;
    }
    std::string body;
    if (!readWholeFile(body, filesystem_path))
    {
        queue_response(403, build_error_body(403), "text/html", "");
        return;
    }
    queue_response(200, body, resolve_content_type(filesystem_path), "");
    // 
}