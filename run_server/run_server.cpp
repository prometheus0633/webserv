#include "../includes/run_server.hpp"

static run_server *g_server = NULL;

static void handle_signal(int sig)
{
    (void)sig;
    if (g_server)
        g_server->running = false;
}

void safe_epoll_del(int epfd, int fd) {
    if (fd < 0)
        return;
        
    if (epoll_ctl(epfd, EPOLL_CTL_DEL, fd, NULL) < 0 &&
        errno != ENOENT && errno != EBADF) {
        std::cerr << "epoll_ctl DEL failed: " << std::strerror(errno) << std::endl;
        }
}


run_server::run_server(servers &server) : srv(server) {
    running = true;
    setup_sockets_epoll();
    g_server = this;

    signal(SIGINT, handle_signal);
    signal(SIGPIPE, SIG_IGN);
    signal(SIGTERM, handle_signal);
    taking_orders();
    }

run_server::~run_server() {
        if (epfd < 0)
        return;

    // 2. Close CGI pipes
    for (std::map<int, Pipe_info>::iterator it = cgi_pipe_to_client.begin();
         it != cgi_pipe_to_client.end(); ++it)
    {
        int fd = it->first;
        safe_epoll_del(epfd, fd);
        close(fd);
    }
    cgi_pipe_to_client.clear();

    // 3. Close all clients
    for (std::map<int, Client>::iterator it = fd_to_client.begin();
         it != fd_to_client.end(); ++it)
    {
        int fd = it->first;
        safe_epoll_del(epfd, fd);
        close(fd);
    }
    fd_to_client.clear();

    // 4. Close listening sockets
    for (std::map<std::string, int>::iterator it = _listenSockets.begin();
         it != _listenSockets.end(); ++it)
    {
        if (it->second >= 0)
        {
            safe_epoll_del(epfd, it->second);
            close(it->second);
        }
    }
    _listenSockets.clear();

    // 5. Close epoll fd last
    if (epfd >= 0)
    {
        close(epfd);
        epfd = -1;
    }
}

    void run_server::cgi_to_epoll(int client_fd, Client& client) {
        if (client.state == DONE) {
        remove_client_cgi_pipes(client_fd, client);
        return;
    }

    // Add CGI read FD to epoll
    if (client.cgi_info.cgi_out_fd >= 0 &&
        cgi_pipe_to_client.find(client.cgi_info.cgi_out_fd) == cgi_pipe_to_client.end()) {
        
        make_epoll(EPOLLIN | EPOLLRDHUP | EPOLLERR, client.cgi_info.cgi_out_fd, epfd, 
                   EPOLL_CTL_ADD, "error in adding cgi fd to epoll");
                   
        Pipe_info info;
        info.client_fd = client_fd;
        info.is_stdin_pipe = false;
        cgi_pipe_to_client[client.cgi_info.cgi_out_fd] = info;
    }

    // Add CGI write FD to epoll
    if (client.cgi_info.cgi_in_fd >= 0 &&
        cgi_pipe_to_client.find(client.cgi_info.cgi_in_fd) == cgi_pipe_to_client.end()) {
        
        make_epoll(EPOLLOUT | EPOLLRDHUP | EPOLLERR, client.cgi_info.cgi_in_fd, epfd, 
                   EPOLL_CTL_ADD, "error in adding cgi stdin fd to epoll");
                   
        Pipe_info info;
        info.client_fd = client_fd;
        info.is_stdin_pipe = true;
        cgi_pipe_to_client[client.cgi_info.cgi_in_fd] = info;
    }

    // Cleanup stale CGI pipes for this client
    for (std::map<int, Pipe_info>::iterator it = cgi_pipe_to_client.begin(); it != cgi_pipe_to_client.end(); ) {
        if (it->second.client_fd == client_fd &&
            it->first != client.cgi_info.cgi_out_fd &&
            it->first != client.cgi_info.cgi_in_fd) {
            
            safe_epoll_del(epfd, it->first);
            cgi_pipe_to_client.erase(it++);
        } else {
            ++it;
        }
    }
}

void run_server::handle_cgi_pipe_io(int pipefd, uint32_t events) {
    std::map<int, Pipe_info>::iterator it = cgi_pipe_to_client.find(pipefd);
    if (it == cgi_pipe_to_client.end())
        return;
        
    int client_fd = it->second.client_fd;
    std::map<int, Client>::iterator cli_it = fd_to_client.find(client_fd);
    
    // If the client no longer exists, cleanup the pipe
    if (cli_it == fd_to_client.end()) {
        safe_epoll_del(epfd, pipefd);
        cgi_pipe_to_client.erase(it);
        return;
    }

    Client &client = cli_it->second;
    client.handle_cgi_event(events);
    cgi_to_epoll(client_fd, client);
    
    if (client.state != DONE) {
        update_client_epoll(client_fd, client);
    }
}

void run_server::accept_new(int &eventfd) {
    while (true) {
        sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int new_cli_fd = ::accept(eventfd, reinterpret_cast<sockaddr *>(&client_addr), &client_len);
        if (new_cli_fd < 0) {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                return; // Queue drained
                
            std::cerr << "accept() failed: " << std::strerror(errno) << std::endl;
            return;
        }
        
        set_non_blocking(new_cli_fd);

        Client& cli = fd_to_client[new_cli_fd];
        cli.sers = &fd_to_server[eventfd];  
        cli.fd = new_cli_fd;
        
        make_epoll(EPOLLIN | EPOLLRDHUP, cli.fd, epfd, EPOLL_CTL_ADD, "client epoll failed:");
    }
}

void run_server::update_client_epoll(int fd, Client &client) {
    if (client.state == DONE)
        return;
        
    uint32_t ev = EPOLLRDHUP;
    if (client.state == SENDING_RESPONSE) {
        ev |= EPOLLOUT;
    } else {
        ev |= EPOLLIN;
    }
    
    make_epoll(ev, fd, epfd, EPOLL_CTL_MOD, "switch epoll mode failed:");
}

void run_server::handle_client_write(int fd) {
    std::map<int, Client>::iterator it = fd_to_client.find(fd);
    if (it == fd_to_client.end())
        return;

    Client &client = it->second;
    
    if (client.state == SENDING_RESPONSE) {
        client.send_response();
    }
    
    if (client.state == DONE) {
        client.finalize_request_cleanup();
        remove_client_cgi_pipes(fd, client);
        safe_epoll_del(epfd, fd);
        close(fd);
        fd_to_client.erase(fd);
        return;
    } else {
        update_client_epoll(fd, client);
    }
    
    cgi_to_epoll(fd, client);
}

void run_server::handle_client_io(int fd) {
    std::map<int, Client>::iterator it = fd_to_client.find(fd);
    if (it == fd_to_client.end())
        return;

    Client &client = it->second;
    char buffer[BUFFER_SIZE]; // Note: buffer[5] is quite small, ensuring this is intentional for chunked testing.
    memset(buffer, 0, sizeof(buffer));

    ssize_t bytes_read = recv(fd, buffer, sizeof(buffer), 0);

    if (bytes_read > 0) {
        client.treat_data(buffer, bytes_read);
        if (client.state == DONE) {
            client.finalize_request_cleanup();
            remove_client_cgi_pipes(fd, client);
            safe_epoll_del(epfd, fd);
            close(fd);
            fd_to_client.erase(fd);
        } else {
            update_client_epoll(fd, client);
            cgi_to_epoll(fd, client);
        }
    } 
    else if (bytes_read == 0) { 
        // Client disconnected gracefully
        client.finalize_request_cleanup();
        remove_client_cgi_pipes(fd, client);
        safe_epoll_del(epfd, fd);
        close(fd);
        fd_to_client.erase(fd);
    } 
    else 
        return;
}

void run_server::taking_orders() {
    std::vector<struct epoll_event> events(64);
    
    while (running) {
        check_cgi_timeouts();
        int nfds = ::epoll_wait(epfd, &events[0], events.size(), 1000);
        if (nfds < 0) {
            if (errno == EINTR)
                continue;
            throw std::runtime_error(std::string("epoll_wait() failed: ") + std::strerror(errno));
        }
        
        for (int i = 0; i < nfds && running; ++i) {
            int eventfd = events[i].data.fd;
            bool is_listen = (fd_to_server.find(eventfd) != fd_to_server.end());
            bool is_cgi_fd = (cgi_pipe_to_client.find(eventfd) != cgi_pipe_to_client.end());
            
            // Handle Epoll Errors
            if (events[i].events & (EPOLLERR)) {
                if (is_listen) {
                    std::cerr << "CRITICAL: Listening socket " << eventfd << " encountered an error!" << std::endl;
                } 
                else if (is_cgi_fd) {
                    handle_cgi_pipe_io(eventfd, events[i].events);
                } 
                else {
                    std::map<int, Client>::iterator it = fd_to_client.find(eventfd);
                    if (it != fd_to_client.end()) {
                        remove_client_cgi_pipes(eventfd, it->second);
                       it->second.finalize_request_cleanup();
                        it->second.state = DONE;
                    }
                    safe_epoll_del(epfd, eventfd);
                    close(eventfd);
                    fd_to_client.erase(eventfd);
                }
                continue;
            }
            
            // Handle standard I/O events
            if (is_listen) {
                accept_new(eventfd);
            } 
            else if (is_cgi_fd) {
                handle_cgi_pipe_io(eventfd, events[i].events);
            } 
            else {
                if ((events[i].events & EPOLLIN) && fd_to_client.find(eventfd) != fd_to_client.end()) {
                    handle_client_io(eventfd);
                }
                if ((events[i].events & EPOLLOUT) && fd_to_client.find(eventfd) != fd_to_client.end()) {
                    handle_client_write(eventfd);
                }
            }
        }

        // Dynamic resizing of events vector
        if (nfds == static_cast<int>(events.size())) {
            events.resize(events.size() * 2);
        } else if (nfds < static_cast<int>(events.size()) / 2 && events.size() > 128) {
            events.resize(events.size() / 2);
        }
    }
}


void run_server::check_cgi_timeouts() {
    const int now = static_cast<int>(std::time(NULL));
    for (std::map<int, Client>::iterator it = fd_to_client.begin(); it != fd_to_client.end(); ++it) {
        const int client_fd = it->first;
        Client &client = it->second;

        if (client.state != CGI_WAIT || client.cgi_info.child_done)
            continue;
        if (client.cgi_info.cgi_time_out <= 0 || now < client.cgi_info.cgi_time_out)
            continue;

        if (client.cgi_info.cgi_pid > 0)
            kill(client.cgi_info.cgi_pid, SIGKILL);

        if (client.cgi_info.cgi_in_fd >= 0)
            close(client.cgi_info.cgi_in_fd);
        if (client.cgi_info.cgi_out_fd >= 0)
            close(client.cgi_info.cgi_out_fd);

        if (client.cgi_info.write_buffer) {
            if (client.cgi_info.write_buffer->is_open())
                client.cgi_info.write_buffer->close();
            delete client.cgi_info.write_buffer;
            client.cgi_info.write_buffer = NULL;
        }

        if (client.cgi_info.cgi_pid > 0)
            waitpid(client.cgi_info.cgi_pid, NULL, WNOHANG);

        client.cgi_info.cgi_pid = -1;
        client.cgi_info.cgi_in_fd = -1;
        client.cgi_info.cgi_out_fd = -1;
        client.cgi_info.child_done = true;
        client.cgi_info.stdin_closed = true;
        client.cgi_info.stdout_closed = true;
        client.cgi_info.cgi_exit_status = 1;

        remove_client_cgi_pipes(client_fd, client);
        client.queue_error_response(504);
        update_client_epoll(client_fd, client);
    }
}

void run_server::remove_client_cgi_pipes(int client_fd, Client &client) {
    for (std::map<int, Pipe_info>::iterator it = cgi_pipe_to_client.begin(); it != cgi_pipe_to_client.end(); ) {
        if (it->second.client_fd == client_fd) {
            int pipe_fd = it->first;
            safe_epoll_del(epfd, pipe_fd);
            
            if (pipe_fd == client.cgi_info.cgi_out_fd || pipe_fd == client.cgi_info.cgi_in_fd) {
                close(pipe_fd);
            }
            cgi_pipe_to_client.erase(it++);
        } else {
            ++it;
        }
    }
    
    // Reset CGI state
    client.cgi_info.cgi_out_fd = -1;
    client.cgi_info.cgi_in_fd = -1;
}
