#ifndef RUN_SERVER_HPP
#define RUN_SERVER_HPP

#include <map>
#include <string>
#include <vector>
#include <sys/epoll.h>
#include "config.hpp"
#include "fileMgmnt.hpp"
#include "Client.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <iostream>


struct Pipe_info{
    int client_fd;
    bool is_stdin_pipe; // to know which pipefd is this , useful for management
};

class run_server{
        servers &srv;
        void setup_sockets_epoll();
        void taking_orders();
        void accept_new(int &eventfd);
        void handle_client_io(int fd);
        void handle_client_write(int fd);
        void update_client_epoll(int fd, Client &client);
        int create_listen_socket(const std::string &host, long port);
        void cgi_to_epoll(int client_fd, Client& client);
        void handle_cgi_pipe_io(int pipefd, uint32_t events);
        // void shutdown_server();
        void remove_client_cgi_pipes(int client_fd, Client& client);
        void check_cgi_timeouts();

        std::map<std::string, int> _listenSockets;

        std::map<int, std::vector<server*> > fd_to_server;

        int epfd;

        std::map<int, Client> fd_to_client;
        std::map<int, Pipe_info> cgi_pipe_to_client;
    public:
        run_server(servers &conf);
        bool running;
        ~run_server();
};



#endif