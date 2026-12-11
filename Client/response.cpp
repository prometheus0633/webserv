#include "../includes/Client.hpp"

std::string Client::resolve_content_type(const std::string &path) const
{
    std::size_t dot = path.find_last_of('.');
    if (dot == std::string::npos)
        return "application/octet-stream";
    std::string ext = path.substr(dot + 1);

    if (ext == "html" || ext == "htm") return "text/html";
    if (ext == "css") return "text/css";
    if (ext == "js") return "application/javascript";
    if (ext == "json") return "application/json";
    if (ext == "txt") return "text/plain";
    if (ext == "png") return "image/png";
    if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
    if (ext == "gif") return "image/gif";
    if (ext == "svg") return "image/svg+xml";
    if (ext == "pdf") return "application/pdf";
    if (ext == "py") return "text/plain";
    return "application/octet-stream";
}


std::string Client::status_text(int code) const     

{
    switch (code)
    {
        case 200: return "OK";
        case 201: return "Created";
        case 204: return "No Content";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 303: return "See Other";
        case 307: return "Temporary Redirect";
        case 308: return "Permanent Redirect";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 415: return "Unsupported Media Type";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        case 502: return "Bad Gateway";
        case 504: return "Gateway Timeout";
        default: return "Unknown";
    }
}

void Client::send_response()
{
    if (response_buffer.empty())
    {
        state = DONE;
        return;
    }

  
    std::size_t remaining = response_buffer.size() - response_sent;
    if (remaining == 0)
    {
        state = DONE;
        return;
    }
    
    ssize_t sent = send(fd, response_buffer.data() + response_sent, remaining, 0);
    if (sent < 0)
        return;
    if (sent == 0)
    {
        state = DONE;
        return;
    }

    response_sent += static_cast<std::size_t>(sent);
    if (response_sent >= response_buffer.size())
        state = DONE;
}



void Client::queue_response(int status_code, const std::string &body, const std::string &content_type, const std::string &extra_headers)
{
    std::cout <<  "status code : " << status_code << std::endl; 
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status_code << " " << status_text(status_code) << "\r\n";
    oss << "Content-Length: " << body.size() << "\r\n";
    if (!content_type.empty())
        oss << "Content-Type: " << content_type << "\r\n";
    for (std::size_t i = 0; i < response_set_cookie_headers.size(); ++i)
        oss << "Set-Cookie: " << response_set_cookie_headers[i] << "\r\n";
    response_set_cookie_headers.clear();
    if (!extra_headers.empty())
        oss << extra_headers;
    oss << "Connection: close\r\n\r\n";
    oss << body;
    response_buffer = oss.str();
    response_sent = 0;
    close_after_response = true;
    state = SENDING_RESPONSE;
}

void Client::queue_error_response(int status_code)
{
    queue_response(status_code, build_error_body(status_code), "text/html", "");
}
