#include "../includes/Client.hpp"


static std::string normalize_cgi_extension(std::string ext)
{
    if (!ext.empty() && ext[0] == '.')
        ext = ext.substr(1);
    for (std::size_t i = 0; i < ext.size(); ++i)
        ext[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(ext[i])));
    return ext;
}


static bool is_direct_cgi_token(const std::string &cgi_path)
{
    return cgi_path == "auto" || cgi_path == "self" || cgi_path == "direct" || cgi_path == "shebang";
}

static std::string default_cgi_path_for_extension(const std::string &ext)
{
    if (ext == "py" || ext == "pyw") return "python3|python";
    if (ext == "php" || ext == "php3" || ext == "php4" || ext == "php5" || ext == "php7" || ext == "php8" || ext == "phtml") return "php-cgi|php";
    if (ext == "sh") return "sh";
    if (ext == "bash") return "bash|sh";
    if (ext == "zsh") return "zsh|sh";
    if (ext == "ksh") return "ksh|sh";
    if (ext == "pl" || ext == "pm") return "perl";
    if (ext == "rb" || ext == "ru") return "ruby";
    if (ext == "js" || ext == "mjs" || ext == "cjs") return "node|nodejs";
    if (ext == "lua") return "lua";
    if (ext == "tcl") return "tclsh";
    if (ext == "r") return "Rscript";
    if (ext == "ps1") return "pwsh|powershell";
    if (ext == "exs" || ext == "ex") return "elixir";
    if (ext == "erl") return "escript";
    if (ext == "groovy") return "groovy";
    if (ext == "cgi" || ext == "run" || ext == "bin") return "auto";
    return "";
}

static std::string cgi_path_for_index(const location *loc, std::size_t index, const std::string &ext)
{
    if (loc->cgi_paths.empty())
        return "";
    std::string configured = loc->cgi_paths.size() == 1 ? loc->cgi_paths[0] : loc->cgi_paths[index];
    if (configured == "default" || configured == "builtin")
        return default_cgi_path_for_extension(ext);
    return configured;
}

static Cgi_Handler find_cgi_interpreter(const location *loc, const std::string &filesystem_path)
{
    Cgi_Handler handler;
    std::size_t dot = filesystem_path.find_last_of('.');
    if (dot == std::string::npos)
        return handler;

    std::string file_ext = normalize_cgi_extension(filesystem_path.substr(dot));
    for (std::size_t i = 0; i < loc->cgi_exts.size(); ++i)
    {
        if (file_ext == normalize_cgi_extension(loc->cgi_exts[i]))
        {
            handler.path = cgi_path_for_index(loc, i, file_ext);
            handler.direct_exec = is_direct_cgi_token(handler.path);
            if (handler.direct_exec)
                handler.path = filesystem_path;
            return handler;
        }
    }

    return handler;
}

bool Client::handle_cgi(const location *loc, std::string &filesystem_path)
{
    Cgi_Handler cgi_handler = find_cgi_interpreter(loc, filesystem_path);
    if (!cgi_handler.path.empty())
    {
        std::string script_path = filesystem_path;
        if (!file_exists(script_path.c_str()) && !script_path.empty() && script_path[0] == '/')
        {
            std::string relative_script = script_path.substr(1);
            if (file_exists(relative_script.c_str()))
                script_path = relative_script;
            if (!file_exists(script_path.c_str()))
            {
                queue_response(404, build_error_body(404), "text/html", "");
                return true;
            }
        }
        if (!execute_cgi(cgi_handler.path, script_path, stringTools::get_query(target), cgi_handler.direct_exec))
        {
            queue_response(502, build_error_body(502), "text/html", "");
            return true;
        }
        return true;
    }
    return false;
}