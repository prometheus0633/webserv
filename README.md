*This project has been created as part of the 42 curriculum by obouchou, ayhakimi.

# webserv

## Description

**webserv** is a fully functional HTTP/1.1 server written in C++98, built as part of the 42 school curriculum. The goal is to implement a non-blocking, event-driven web server from scratch — similar in spirit to NGINX — capable of serving static websites, handling file uploads, and executing CGI scripts.

The server is driven by a single `epoll()`.

---

## Features

- Non-blocking I/O using a single `epoll()` event loop
- Support for HTTP methods: **GET**, **POST**, **DELETE**
- Serving fully static websites
- File uploads from clients
- CGI execution based on file extension (e.g. `.php`, `.py`)
- Configurable via an NGINX-inspired configuration file
- Multiple virtual servers listening on different interface:port pairs
- Custom error pages with fallback defaults
- Configurable per-route rules (accepted methods, redirections, root directory, directory listing, default file)
- Maximum client body size enforcement
- Chunked request un-chunking for CGI
- Accurate HTTP response status codes
- Bonus: cookie and session management support
- Bonus: multiple CGI type handling

---

## Instructions

### Requirements

- A Unix-based OS (Linux or macOS)
- `c++` compiler with C++98 support
- For CGI: `php-cgi` and/or `python3` installed

### Compilation

```bash
make
```

This produces the `webserv` executable. The Makefile supports the standard rules: `all`, `clean`, `fclean`, `re`.

### Execution

```bash
./webserv [configuration_file]
```

If no configuration file is provided, the server will look for one in a default path.

### Example

```bash
./webserv config/default.conf
```

Then open your browser at `http://localhost:8080` (or whichever port is configured).

### Configuration file

The configuration file follows an NGINX-inspired syntax. Example:

```nginx
server {
    listen 8080;
    server_name localhost;

    error_page 404 /errors/404.html;
    client_max_body_size 10M;

    location / {
        root /var/www/html;
        index index.html;
        methods GET POST;
        autoindex off;
    }

    location /upload {
        methods POST DELETE;
        upload_store /var/www/uploads;
    }

    location /cgi-bin {
        methods GET POST;
        cgi_ext .php /usr/bin/php-cgi;
        cgi_ext .py /usr/bin/python3;
    }
}
```

### Testing

Use a browser, curl, or a dedicated test script to exercise the server:
bash# GET request
curl -v http://localhost:8080/

# POST request with a body
curl -v -X POST -d "key=value" http://localhost:8080/submit

# Upload a file
curl -v -X POST -F "file=@/path/to/file.txt" http://localhost:8080/upload

# DELETE request
curl -v -X DELETE http://localhost:8080/upload/file.txt
Stress-test using tools like siege, wrk, or a custom Python/Golang script. Compare behaviour against NGINX where in doubt.


# Resources
# Core Concepts

Socket Programming in C/C++ – GeeksForGeeks
I/O Multiplexing: select / poll / epoll – GeeksForGeeks
HTTP Request/Response Structure – GeeksForGeeks
CGI (Common Gateway Interface) explained – GeeksForGeeks
RFC 3875 – The CGI/1.1 Specification
RFC 7230 – HTTP/1.1 Message Syntax

### AI Usage

AI tools were used during this project for the following tasks:

- Getting explanations of HTTP RFC sections and CGI environment variable conventions
- Helping debug edge cases in HTTP request parsing logic 
- Brainstorming test scenarios for stress testing and edge case coverage

All AI-generated code or logic was reviewed, understood, and validated by the team before being integrated into the project.