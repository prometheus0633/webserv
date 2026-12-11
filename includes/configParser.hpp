#ifndef CONFIGPARSER_HPP
#define CONFIGPARSER_HPP

#include <string>
#include <vector>
#include <map>
#include "stringTools.hpp"
#include "fileMgmnt.hpp"

#define LISTEN "listen"
#define SERVER_NAME "server_name"
#define MAX_BODY_SIZE  "max_body_size"
#define ROOT "root"
#define INDEX "index"
#define ERROR_PAGE "error_page"

#define LOCATION "location"
#define ALLOWED_METHODS "allow_methods"
#define REDIRECT "return"
#define UPLOAD_ENABLE "upload_enable"
#define UPLOAD_STORE "upload_store"
#define CGI_EXT "cgi_ext"
#define CGI_PATH "cgi_path"

#include "config.hpp"

class server;
struct listen;
class location;


class configParser{

    static void cleanContent(std::string &content , std::vector<std::string> &tokens);
    static void parseListen(struct _listen &lis, std::string &token, bool &did_listen);
    static void parseError(std::map<int, std::string> &error, std::vector<std::string> &tokens, std::size_t &i);
    static void parse_max_body_size(size_t& max_body_size, std::string &size_str);
    static void parse_location(std::vector<location>& locations, const std::vector<std::string>& tokens, std::size_t& i);
    static void fillData(std::vector<server> &servers, std::vector<std::string> &tokens);
    static void valid_data(std::vector<server> &servers);


    static void parse_single_string(const std::vector<std::string>& tokens, std::size_t& i, std::string& target, const std::string& directive);

    static void parse_boolean(const std::vector<std::string>& tokens, std::size_t& i, bool& target, const std::string& directive);

    static void parse_string_list(const std::vector<std::string>& tokens, std::size_t& i, std::vector<std::string>& target, const std::string& directive);

    public:
        static int parse_config(std::vector<server> &servers, std::string &config_path);
};


#endif