#ifndef STRINGTOOLS_HPP
#define STRINGTOOLS_HPP

#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <csignal>
#include <cstddef>
#include <fstream>
#include <ios>
#include <sstream>
#include <ctime>
#include <sys/stat.h>
#include <climits>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>

class stringTools{
    public:
        static bool isDelimiter(char c);
        static bool isDigits(std::string &str);
        static bool inRange(std::string &str, double s, double e);
        static bool isValidIp(std::string &ip);
        static void split(std::vector<std::string> &tokens, std::string &content);
        static void split(std::vector<std::string> &tokens, const std::string &content, char delimiter);
        static std::string trim_http_space(const std::string &value);
        static std::string strip_query(const std::string &target);
        static std::string get_query(const std::string &target);
        static std::string trim_trailing_slashes(const std::string &path);
        static std::string extract_quoted_param(const std::string &header_value, const std::string &param_name);
        static std::string html_escape(const std::string &s);

    };

#endif