#include "../includes/stringTools.hpp"
#include <cstddef>
#include <string>

bool stringTools::isDelimiter(char c){
    return (c == '{' || c == '}' || c == ';');
}

bool stringTools::isDigits(std::string &str){
    for (std::size_t i = 0; i < str.size(); i++){
        if (!std::isdigit(str[i]))
            return 0;
    }
    return 1;
}

bool stringTools::inRange(std::string &str, double s, double e){
    double d = std::strtod(str.c_str(),NULL);

    return (d >= s && d <= e);
}

bool stringTools::isValidIp(std::string &ip){
    std::vector<std::string> divided;
    bool flag = true;
    std::size_t j = 0;
    while (j < ip.size())
    {
        if (ip[j] == '.' && !flag)
            return 0;
        else if (ip[j] == '.')
            flag = false;
        else
            flag = true;
        j++;
    }

    split(divided, ip, '.');

    if (divided.size() != 4)
        return 0;
    int i = 0;
    while (i < 4){
        if (!isDigits(divided[i]) || !inRange(divided[i], 0, 255))
            return 0;
        i++;
    }
    return 1;
}

void stringTools::split(std::vector<std::string> &tokens, std::string &content){

    std::stringstream ss(content);
    std::string token;

    while (ss >> token) {
        tokens.push_back(token);
    }
}

void stringTools::split(std::vector<std::string> &tokens, const std::string &content, char delimiter) {
    std::stringstream ss(content);
    std::string token;

    while (std::getline(ss, token, delimiter)) {
        // Optional: strict check to avoid empty strings (e.g., if you have "a::b")
        if (!token.empty()) {
            tokens.push_back(token);
        }
    }
}

std::string stringTools::trim_http_space(const std::string &value)
{
    std::size_t start = 0;
    while (start < value.size() && (value[start] == ' ' || value[start] == '\t'))
        ++start;

    std::size_t end = value.size();
    while (end > start && (value[end - 1] == ' ' || value[end - 1] == '\t'))
        --end;

    return value.substr(start, end - start);
}

std::string stringTools::strip_query(const std::string &target)
{
    std::size_t pos = target.find('?');
    return (pos == std::string::npos) ? target : target.substr(0, pos);
}

std::string stringTools::get_query(const std::string &target)
{
    std::size_t pos = target.find('?');
    return (pos == std::string::npos) ? "" : target.substr(pos + 1);
}


std::string stringTools::trim_trailing_slashes(const std::string &path)
{
    std::string out = path;
    while (out.size() > 1 && out[out.size() - 1] == '/')
        out.erase(out.size() - 1);
    return out;
}

std::string stringTools::extract_quoted_param(const std::string &header_value, const std::string &param_name)
{
    std::size_t pos = header_value.find(param_name + "=");
    if (pos == std::string::npos)
        return  "";
    std::size_t value_start = pos + param_name.size() + 1;
    if (value_start >= header_value.size())
        return "";
    if (header_value[value_start] == '"')
    {
        std::size_t end_quote = header_value.find('"', value_start + 1);
        if (end_quote == std::string::npos)
            return "";
        return  header_value.substr(value_start + 1, end_quote - value_start - 1);
    }
    std::size_t value_end = header_value.find(';', value_start);
    if (value_end == std::string::npos)
        value_end = header_value.size();
    return  stringTools::trim_http_space(header_value.substr(value_start, value_end - value_start));
}


std::string stringTools::html_escape(const std::string &s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        if (s[i] == '&') out += "&amp;";
        else if (s[i] == '<') out += "&lt;";
        else if (s[i] == '>') out += "&gt;";
        else if (s[i] == '\"') out += "&quot;";
        else out += s[i];
    }
    return out;
}