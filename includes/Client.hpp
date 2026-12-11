#ifndef CLIENT_HPP
#define CLIENT_HPP

//---------------INCLUDES-----------------

#include "config.hpp"
#include "configParser.hpp"
#include <algorithm>
#include <stdint.h>
#include <fstream>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <ios>
#include <iterator>
#include <ostream>
#include <sstream>
#include <ctime>
#include <string>
#include <sys/stat.h>

//---------------MACROS -----------------
#define BUFFER_SIZE 8192



//---------------STRUCTS AND ENUMS-----------------
enum chunk_state
{
    CHUNK_SIZE,
    CHUNK_DATA,
    CHUNK_CRLF,
    CHUNK_DONE
};

struct Chunk_infos
{
    chunk_state state;
    size_t chunk_size;
    size_t chunk_received;
    std::string chunk_buffer;
};


enum ClientState {
    READING_HEADERS,    // Looking for \r\n\r\n
    READING_BODY,       // Reading the body based on Content-Length or chunked encoding
    PROCESSING,        // Checking permissions, opening files, or running CGI
    CGI_WAIT,      // Downloading a large POST body
    SENDING_RESPONSE, // Pushing data to the client
    DONE                // Ready to be reset for Keep-Alive
};


struct Cgi_Handler
{
    std::string path;
    bool direct_exec;

    Cgi_Handler() : path("") , direct_exec(false) {};
};
struct CGI{
    std::string cgi_buffer;
    int cgi_out_fd;
    int cgi_in_fd;
    int cgi_exit_status;
    bool close_after_response;
    pid_t cgi_pid;

    bool stdin_closed;
    bool stdout_closed;
    bool child_done;

    std::ifstream *write_buffer;
    bool cgi_eof;
    int cgi_time_out;

};

//---------------CLASS DEFINITION-----------------
class Client {

        // initialization and reset
        void reset_request_fields();
        //parsing headers and request line
        void parse_header(char buffer[BUFFER_SIZE], int size);
        void read_body(char buffer[BUFFER_SIZE], int size);
        bool parse_request_line(const std::string &line);
        bool parse_headers_block(const std::string &headers_block);
        size_t effective_max_body_size() const;


        // reading body and writing to file
        bool data_to_file(const char *data, size_t len);
        void remaining_to_file(std::size_t body_offset);

        // handling chunked body
        void process_chunked_body();

        // building response
        void get_server_block();
        void build_response();
        bool get_location_info();
        bool is_method_allowed(const location &loc) const;
        std::string extract_host_name() const;
        std::string sanitize_uri_path(const std::string &uri_path) const;
        bool location_matches(const std::string &path, const std::string &location_path) const;
        const location* find_best_location(const std::string &sanitized_path) const;

        // sending response and error handling
        void queue_response(int status_code, const std::string &body, const std::string &content_type, const std::string &extra_headers);
        std::string build_error_body(int status_code) const;
        std::string resolve_error_page_path(int status_code) const;
        std::string resolve_content_type(const std::string &path) const;
        std::string status_text(int code) const;        
        
        // autoindex and uploads
        std::string build_autoindex_page(const std::string &fs_path, const std::string &request_path) const;
        bool save_uploaded_file(const location &loc, std::string &saved_path, int &error_code, std::string &error_message);
        bool dir_listening(const location* loc, std::string& filesystem_path,  std::string& path_only);

        // cgi related
        bool execute_cgi(const location &loc, const std::string &filesystem_path, const std::string &query);
        bool execute_cgi(const std::string &cgi_path, const std::string &script_path, const std::string &query, bool direct_exec);
        void get_cgi_environment( const std::string &script_path, const std::string &query, std::vector<std::string> &env_strings);
        bool handle_cgi(const location *loc, std::string &filesystem_path);


        // cookie related
        void parse_cookie_header();
        std::string get_cookie(const std::string &name) const;
        void add_set_cookie(const std::string &name, const std::string &value, const std::string &attrs);
        void print_cookie();
        
        



    public:
        int fd;
        ClientState state;
        bool is_chunk;
        Chunk_infos chunk_info;
        CGI cgi_info;
        server *matched_server; //turn sers into this when matching with names or taking default server block which is 0
        std::vector<server*> *sers;
        std::vector<std::string> sorted_locations;

        std::string request_buffer;
        std::string method;
        std::string target;
        std::string http_version;
        std::map<std::string, std::string> important_headers;
        std::map <std::string, std::string> request_cookies;
        std::vector<std::string> response_set_cookie_headers;
        std::string body_file_path;
        size_t content_length;
        size_t body_received;
        std::string response_buffer;
        size_t response_sent;
        bool close_after_response;
        Client();

        

        void treat_data(char buffer[BUFFER_SIZE], int size);
        void handle_cgi_event(uint32_t event);
        void queue_error_response(int status_code);
        void send_response();
        // cleanup
        void finalize_request_cleanup();
};

std::string compute_upload_storage_root(const server *srv, const location &loc);


#endif