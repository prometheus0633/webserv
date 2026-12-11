
#ifndef CONFIG_HPP
#define CONFIG_HPP

#include <string>
#include <vector>
#include <map>
#include "configParser.hpp"

struct _listen{
    std::string host;
    std::string port;
};


class location {
public:
    std::string path;               // Path for the location, e.g., "/images"
    std::string root;               // Root directory for the location  // if root is empty, it will inherit the server root
    std::vector<std::string> index;
    std::vector<std::string> allowed_methods; 
    size_t max_body_size;
    bool has_max_body_size;
    bool autoindex;
    int redirect_code;
    std::string redirect_target;
    bool upload_enable;
    std::string upload_store;
    std::string cgi_ext;
    std::string cgi_path;
    std::vector<std::string> cgi_exts;
    std::vector<std::string> cgi_paths;

    location()
                : path(""), root(""), index(), allowed_methods(), max_body_size(0),
                    has_max_body_size(false), autoindex(false), redirect_code(0), redirect_target(""),
                    upload_enable(false), upload_store(""), cgi_ext(""), cgi_path("") {};
};

class server{
    public:
        unsigned int id;
        struct _listen listen;
        std::vector<std::string> name;
        std::string root;
        std::vector<std::string> index;
        std::map<int, std::string> error;
        size_t max_body_size;
        std::vector<location> locations;
        server () : max_body_size(4096){};
        server(const unsigned int &id);

        bool did_listen;
};

class servers{
    std::vector<server> ser;
    public:

        
        servers(std::string config_path);
        std::vector<server> &data(){ return ser;}
        const std::vector<server> &data() const { return ser; }
        
        void printConfig() const;

        size_t size(){
            return ser.size();
        }
        server &operator[](std::size_t &index){
            return ser[index];
        }

};


#endif
