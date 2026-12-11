#include "../includes/fileMgmnt.hpp"
#include <fcntl.h>
#include <cerrno>

bool readWholeFile(std::string &content, std::string &config_path){
    std::ifstream file(config_path.c_str(), std::ios::binary);
    if (!file.is_open())
        return false;

    std::stringstream buffer;

    buffer << file.rdbuf();
    content = buffer.str();

    file.close();
    return true;
}

void readWholeFile(std::string &content, int fd){
    char buffer[4096];
    ssize_t bytes_read;

    while ((bytes_read = read(fd, buffer, sizeof(buffer))) > 0) {
        content.append(buffer, bytes_read);
    }

    if (bytes_read == -1) {
        // Handle error (e.g., check errno for EINTR or EIO)
        // Throw an exception or return what you have so far
    }
}

void close_pipe(int p[2]){
    close(p[0]);
    close(p[1]);
}

bool isDirectory(const char *path) {
    struct stat statbuf;
    
    if (stat(path, &statbuf) != 0) {
        return false; 
    }
    
    return S_ISDIR(statbuf.st_mode);
}

void set_non_blocking(int &fd) {
    int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags < 0)
        throw std::runtime_error(std::string("fcntl(F_GETFL) failed: ") + std::strerror(errno));
    if (::fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0)
        throw std::runtime_error(std::string("fcntl(F_SETFL) failed: ") + std::strerror(errno));
}


void make_epoll(uint32_t events, int fd, int epfd, int ft, const char *emsg){
    static epoll_event event;
    std::memset(&event, 0, sizeof(event));
    event.events = events;
    event.data.fd = fd;
    if (epoll_ctl(epfd, ft, fd, &event) < 0) {
        std::cerr << emsg << std::strerror(errno) << std::endl;
        close(fd);
    }
}

bool file_exists(const char *path) {
    struct stat buffer;
    return (stat(path, &buffer) == 0);
}

bool create_dir(const char *dir)
{
    if (!file_exists(dir))
    {
        if (mkdir("www/uploads", 0755) != 0)
            return false;
    }
    else if (!isDirectory(dir))
        return false;
    return true;
}

bool create_file(const char *path){
    std::ofstream out(path);
    if (!out.is_open())
        return false;
    out.close();
    return true;
}

bool read_file_content(const std::string &path, std::string &out) 
{
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in.is_open())
        return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}
