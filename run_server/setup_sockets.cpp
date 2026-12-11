#include "../includes/run_server.hpp"

int run_server::create_listen_socket(const std::string &host, long port) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0); // INET: ipv4, SOCK_STREAM: TCP, 0: default
    if (sockfd < 0) {
        throw std::runtime_error("socket creation failed: " + std::string(strerror(errno)));
    }

    int opt = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        close(sockfd);
        throw std::runtime_error("setsockopt(SO_REUSEADDR) failed: " + std::string(strerror(errno)));
    }

    set_non_blocking(sockfd);
    
    sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    
    if (host == "0.0.0.0") {
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
    } else {
        if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
            close(sockfd);
            throw std::runtime_error("invalid IP address: " + host);
        }
    }

    if (bind(sockfd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0) {
        close(sockfd);
        throw std::runtime_error("bind() failed: " + std::string(strerror(errno)));
    }

    if (listen(sockfd, SOMAXCONN) < 0) {
        close(sockfd);
        throw std::runtime_error("listen() failed: " + std::string(strerror(errno)));
    }
    
    std::cout << "New server socket: " << sockfd << std::endl;
    return sockfd;
}





// the main fucntion for setuping the server sockets and epoll, it creates a socket for each unique host:port combination in the config, binds and listens on it, and adds it to the epoll instance for monitoring incoming connections.
void run_server::setup_sockets_epoll() {
    epfd = epoll_create1(0);
    if (epfd == -1) {
        throw std::runtime_error("epoll_create1 failed: " + std::string(strerror(errno)));
    }

    for (size_t i = 0; i < srv.size(); ++i) {
        std::string key = srv[i].listen.host + ":" + srv[i].listen.port;
        std::map<std::string, int>::iterator it = _listenSockets.find(key); 
        
        // Only create a socket if one doesn't exist for this host:port
        if (it != _listenSockets.end()) {
            fd_to_server[it->second].push_back(&srv[i]);
            continue;
        }
        
        _listenSockets[key] = create_listen_socket(srv[i].listen.host, std::atoi(srv[i].listen.port.c_str()));
        fd_to_server[_listenSockets[key]].push_back(&srv[i]);

        make_epoll(EPOLLIN, _listenSockets[key], epfd, EPOLL_CTL_ADD, "socket epoll failed:");
    }
}