#include "../includes/configParser.hpp"

void configParser::cleanContent(std::string &content, std::vector<std::string> &tokens){
    std::string helper;
    for (std::size_t i = 0; i < content.size(); i++){
        if (stringTools::isDelimiter(content[i]))
        {
            helper += ' ';
            helper += content[i];
            helper += ' ';  //(eg : server{ name kaka ;  }) 
        }
        else if (content[i] == '#'){
            do
                i++;
            while(i < content.size() && content[i] != '\n');
        }
        else
            helper += content[i];
    }
    content = helper;
    stringTools::split(tokens, content);
}

void configParser::parseListen(struct _listen &lis, std::string &token, bool &did_listen){

    if (did_listen)
        throw std::runtime_error("duplicate listen");
    else
        did_listen = true;

    std::vector<std::string> divided;

    stringTools::split(divided, token, ':');

    if (divided.size() == 2){
        if (!stringTools::isValidIp(divided[0]))
            throw std::runtime_error("bad ip adress");
        if (!stringTools::isDigits(divided[1]) || !stringTools::inRange(divided[1], 1024, 65535))
            throw std::runtime_error("bad port number");
        lis.host = divided[0];
        lis.port = divided[1];
    }else if (divided.size() == 1) {
        throw std::runtime_error("bad listen data");
    } else
        throw std::runtime_error("bad listen data");
}

void configParser::parseError(std::map<int, std::string> &error, std::vector<std::string> &tokens, std::size_t &i){
    std::vector<std::string> parts;

    while (i < tokens.size() && tokens[i] != ";")
    {
        parts.push_back(tokens[i]);
        i++;
    }

    if (parts.size() < 2)
        throw std::runtime_error("bad error data");
    
    std::size_t l = 0;
    while (l < parts.size() - 1){
        if (!stringTools::isDigits(parts[l]))
            throw std::runtime_error("bad error data");
        int code = std::atoi(parts[l].c_str());
        if (code < 300 || code > 599) {
            throw std::runtime_error("bad error data");
        }
        error[code] = parts[parts.size() - 1];
        l++;
    }
}

void configParser::parse_max_body_size(size_t& max_body_size, std::string &size_str) {
    if (size_str.empty())
        throw std::runtime_error("bad config file: client_max_body_size value is empty");

    char last_char = size_str[size_str.size() - 1];
    std::string number_part = size_str;

    if (last_char == 'K' || last_char == 'k') {
        number_part = size_str.substr(0, size_str.size() - 1);
        max_body_size = std::atoi(number_part.c_str()) * 1024; // Convert KB to bytes
    }
    else if (last_char == 'M' || last_char == 'm') {
        number_part = size_str.substr(0, size_str.size() - 1);
        max_body_size = std::atoi(number_part.c_str()) * 1024 * 1024; // Convert MB to bytes
    }
    else if (last_char == 'G' || last_char == 'g') {
        number_part = size_str.substr(0, size_str.size() - 1);
        max_body_size = std::atoi(number_part.c_str()) * 1024 * 1024 * 1024; // Convert GB to bytes
    }
    else {
        if (!stringTools::isDigits(size_str))
            throw std::runtime_error("bad config file: client_max_body_size value is not a valid integer");
        max_body_size = std::atoi(size_str.c_str()); // Assume it's in bytes if no suffix
    }
}

void configParser::parse_single_string(const std::vector<std::string>& tokens, std::size_t& i, std::string& target, const std::string& directive) {
    if (++i >= tokens.size() || tokens[i] == ";")
        throw std::runtime_error("bad config file: expected value after '" + directive + "'");
    target = tokens[i];
    if (++i >= tokens.size() || tokens[i] != ";")
        throw std::runtime_error("bad config file: expected ';' after " + directive);
}

void configParser::parse_boolean(const std::vector<std::string>& tokens, std::size_t& i, bool& target, const std::string& directive) {
    if (++i >= tokens.size() || tokens[i] == ";")
        throw std::runtime_error("bad config file: expected value after '" + directive + "'");

    if (tokens[i] == "on") target = true;
    else if (tokens[i] == "off") target = false;
    else throw std::runtime_error("bad config file: " + directive + " accepts only 'on' or 'off'");

    if (++i >= tokens.size() || tokens[i] != ";")
        throw std::runtime_error("bad config file: expected ';' after " + directive);
}

void configParser::parse_string_list(const std::vector<std::string>& tokens, std::size_t& i, std::vector<std::string>& target, const std::string& directive) { //maybe this doesnt work
    if (++i >= tokens.size() || tokens[i] == ";")
        throw std::runtime_error("bad config file: expected value after '" + directive + "'");

    while (i < tokens.size() && tokens[i] != ";") {
        target.push_back(tokens[i]);
        ++i;
    }

    if (i >= tokens.size() || tokens[i] != ";")
        throw std::runtime_error("bad config file: expected ';' after " + directive);
}

void configParser::parse_location(std::vector<location>& locations, const std::vector<std::string>& tokens, std::size_t& i) {
    const std::size_t length = tokens.size();
    
    if (i >= length || tokens[i].empty())
        throw std::runtime_error("bad config file: expected location path");
    std::string path = tokens[i];

    if (++i >= length || tokens[i] != "{")
        throw std::runtime_error("bad config file: expected '{' after location path");
    ++i;

    location newLocation;
    newLocation.path = path;

    while (i < length && tokens[i] != "}") {
        
        if (tokens[i] == ROOT)
            parse_single_string(tokens, i, newLocation.root, "root");
            
        else if (tokens[i] == UPLOAD_STORE)
            parse_single_string(tokens, i, newLocation.upload_store, "upload_store");
            
        else if (tokens[i] == CGI_EXT)
            parse_string_list(tokens, i, newLocation.cgi_exts, "cgi_ext");
            
        else if (tokens[i] == CGI_PATH)
            parse_string_list(tokens, i, newLocation.cgi_paths, "cgi_path");
            
        else if (tokens[i] == "autoindex")
            parse_boolean(tokens, i, newLocation.autoindex, "autoindex");
            
        else if (tokens[i] == UPLOAD_ENABLE)
            parse_boolean(tokens, i, newLocation.upload_enable, "upload_enable");
            
        else if (tokens[i] == INDEX)
            parse_string_list(tokens, i, newLocation.index, "index");

        else if (tokens[i] == MAX_BODY_SIZE) {
            std::string size_str;
            parse_single_string(tokens, i, size_str, "client_max_body_size");
            parse_max_body_size(newLocation.max_body_size, size_str);
            newLocation.has_max_body_size = true;
        }
            
        else if (tokens[i] == ALLOWED_METHODS)
            parse_string_list(tokens, i, newLocation.allowed_methods, "allowed_methods");
            
        else if (tokens[i] == REDIRECT) {
            if (++i >= length) throw std::runtime_error("bad config file: expected status code after 'return'");
            
            std::string code_token = tokens[i];
            if (!stringTools::isDigits(code_token) || !stringTools::inRange(code_token, 300, 399))
                throw std::runtime_error("bad config file: invalid redirect status code");
            newLocation.redirect_code = std::atoi(code_token.c_str());

            if (++i >= length || tokens[i] == ";") throw std::runtime_error("bad config file: expected target after redirect code");
            newLocation.redirect_target = tokens[i];

            if (++i >= length || tokens[i] != ";") throw std::runtime_error("bad config file: expected ';' after return target");
        }
        else {
            throw std::runtime_error("bad config file: unexpected token in location block: " + tokens[i]);
        }
        ++i; // Move to the next directive
    }

    if (i >= length || tokens[i] != "}")
        throw std::runtime_error("bad config file: expected '}' to close location block");
    ++i; // skip '}'
    if (!newLocation.cgi_exts.empty())
        newLocation.cgi_ext = newLocation.cgi_exts[0];
    if (!newLocation.cgi_paths.empty())
        newLocation.cgi_path = newLocation.cgi_paths[0];


    locations.push_back(newLocation);
}

void configParser::fillData(std::vector<server> &servers, std::vector<std::string> &tokens) {
    std::size_t length = tokens.size();
    int j = -1;

    for (std::size_t i = 0; i < length; i++) {
        if (tokens[i] == "server") {
            
            if (++i >= length || tokens[i] != "{")
                throw std::runtime_error("bad config file: expected '{' after server");

            ++i; // Skip '{'
            servers.push_back(server(++j));

            // Parse server config inside the block
            while (i < length && tokens[i] != "}") { 
                
                if (tokens[i] == LISTEN) {
                    std::string listen_str;
                    parse_single_string(tokens, i, listen_str, "listen");
                    parseListen(servers[j].listen, listen_str, servers[j].did_listen);
                }
                else if (tokens[i] == SERVER_NAME) {
                    parse_string_list(tokens, i, servers[j].name, "server_name");
                }
                else if (tokens[i] == ROOT) {
                    parse_single_string(tokens, i, servers[j].root, "root");
                }
                else if (tokens[i] == INDEX) {
                    parse_string_list(tokens, i, servers[j].index, "index");
                }
                else if (tokens[i] == MAX_BODY_SIZE) {
                    std::string size_str;
                    parse_single_string(tokens, i, size_str, "client_max_body_size");
                    parse_max_body_size(servers[j].max_body_size, size_str);
                }
                else if (tokens[i] == ERROR_PAGE) {
                    if (++i >= length) 
                        throw std::runtime_error("bad config file: expected values after error_page");
                    
                    parseError(servers[j].error, tokens, i);
                    
                    if (i >= length || tokens[i] != ";")
                        throw std::runtime_error("bad config file: expected ';' after error_page");
                }
                else if (tokens[i] == LOCATION) {
                    if (++i >= length)
                        throw std::runtime_error("bad config file: expected location path");
                    
                    parse_location(servers[j].locations, tokens, i);
                    continue; 
                }
                else {
                    throw std::runtime_error("bad config file: unexpected token in server block: " + tokens[i]);
                }
                ++i; 
            }

            if (i >= length || tokens[i] != "}")
                throw std::runtime_error("bad config file: expected '}' to close server block");
        }
    }
}

void configParser::valid_data(std::vector<server> &servers) {
    if (servers.empty())
        throw std::runtime_error("bad config file: no server block found");

    for (size_t i = 0; i < servers.size(); ++i) {
        std::ostringstream oss;
        oss << servers[i].id;
        std::string id = oss.str();


        if (servers[i].listen.port.empty())
            throw std::runtime_error("bad config file: missig listen in server block: " + id);

        if (servers[i].max_body_size <= 0)
            throw std::runtime_error("bad config file: client_max_body_size cannot be zero in server block: " + id);

        if (servers[i].locations.empty())
            throw std::runtime_error("bad config file: server block has no location in server block: " + id);

        bool has_valid_catch_all = false;
        for (size_t j = 0; j < servers[i].locations.size(); ++j) {
            if (servers[i].locations[j].path == "/" && !servers[i].locations[j].root.empty()) {
                has_valid_catch_all = true;
                break;
            }
        }

        if (servers[i].root.empty() && !has_valid_catch_all)
            throw std::runtime_error("bad config file: missing server root, and no default 'location /' with a root exists in server: " + id);

        for (size_t j = 0; j < servers[i].locations.size(); ++j) {
            location &loc = servers[i].locations[j];

            if (loc.root.empty() && !servers[i].root.empty())
                loc.root = servers[i].root;
            if (loc.index.empty() && !servers[i].index.empty())
                loc.index = servers[i].index;
            if (!loc.has_max_body_size)
                loc.max_body_size = servers[i].max_body_size;
            else if (loc.max_body_size == 0)
                throw std::runtime_error("bad config file: client_max_body_size cannot be zero in location '" + loc.path + "'");

            bool is_redirect_only = (loc.redirect_code != 0);
            if (!is_redirect_only && loc.root.empty())
                throw std::runtime_error("bad config file: location '" + loc.path + "' has no root and no server root to inherit from in server block: " + id);

            if (loc.redirect_code != 0 && loc.redirect_target.empty())
                throw std::runtime_error("bad config file: return code without target in location '" + loc.path + "'");
            if (loc.redirect_code == 0 && !loc.redirect_target.empty())
                throw std::runtime_error("bad config file: return target without code in location '" + loc.path + "'");

            if (loc.upload_enable && loc.upload_store.empty())
                throw std::runtime_error("bad config file: upload_enable on requires upload_store in location '" + loc.path + "'");
            if (!loc.upload_enable && !loc.upload_store.empty())
                throw std::runtime_error("bad config file: upload_store requires upload_enable on in location '" + loc.path + "'");

            if (loc.cgi_exts.empty() != loc.cgi_paths.empty())
                throw std::runtime_error("bad config file: cgi_ext and cgi_path must be set together in location '" + loc.path + "'");
            if (loc.cgi_paths.size() != 1 && loc.cgi_exts.size() != loc.cgi_paths.size())
                throw std::runtime_error("bad config file: cgi_path must contain one shared handler or the same number of entries as cgi_ext in location '" + loc.path + "'");
            for (std::size_t cgi_i = 0; cgi_i < loc.cgi_exts.size(); ++cgi_i)
            {
                std::string cgi_path = loc.cgi_paths.size() == 1 ? loc.cgi_paths[0] : loc.cgi_paths[cgi_i];
                if (loc.cgi_exts[cgi_i].empty() || cgi_path.empty())
                    throw std::runtime_error("bad config file: empty CGI extension or interpreter in location '" + loc.path + "'");
                if (loc.cgi_exts[cgi_i][0] != '.')
                    throw std::runtime_error("bad config file: CGI extension must start with '.' in location '" + loc.path + "'");
            }


            for (size_t m = 0; m < loc.allowed_methods.size(); ++m) {
                const std::string &method = loc.allowed_methods[m];
                if (method != "GET" && method != "POST" && method != "DELETE" && method != "PUT")
                    throw std::runtime_error("bad config file: unsupported method '" + method + "' in location '" + loc.path + "'");
            }
        }
    }
}


int configParser::parse_config(std::vector<server> &servers, std::string &config_path){
    
    std::string content;
    std::vector<std::string> tokens;

    readWholeFile(content, config_path);
    cleanContent(content, tokens);

    
    // for (std::size_t i = 0; i < tokens.size(); i++) // for Debugging 
    //     std::cout << tokens[i] << std::endl;

    fillData(servers, tokens);
    valid_data(servers); 

    (void)servers;
    return 0;
}