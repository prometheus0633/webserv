# include "../includes/Client.hpp"
#include <unistd.h>


std::string compute_upload_storage_root(const server *srv, const location &loc)
{
    std::string storage_root = loc.upload_store;
    if (storage_root.empty())
        storage_root = "/uploads";

    if (srv && !srv->root.empty())
    {
        std::string server_root = stringTools::trim_trailing_slashes(srv->root);
        if (!storage_root.empty() && storage_root[0] != '/')
            storage_root = server_root + "/" + storage_root;
        else
            storage_root = server_root + storage_root;
    }

    return stringTools::trim_trailing_slashes(storage_root);
}


static bool ensure_dir_recursive(const std::string &path)
{
    if (path.empty())
        return false;
    if (isDirectory(path.c_str()))
        return true;

    std::string current;
    if (path[0] == '/')
        current = "/";

    std::size_t start = (path[0] == '/') ? 1 : 0;
    while (start < path.size())
    {
        std::size_t slash = path.find('/', start);
        std::string part = (slash == std::string::npos) ? path.substr(start) : path.substr(start , slash - start);
        if (!part.empty())
        {
            if (!current.empty() && current[current.size() - 1] != '/')
                current += "/";
            current += part;
            if (!file_exists(current.c_str()))
            {
                if (mkdir(current.c_str(), 0755) != 0 && errno != EEXIST)
                    return false;
            }
            else if (!isDirectory(current.c_str()))
                return  false;
        }
        if (slash == std::string::npos)
            break;
        start = slash + 1;
    }
    return true;
}

static std::string sanitize_file_component(const std::string &raw)
{
    std::string out;
    for (std::size_t i = 0; i < raw.size(); ++i)
    {
        const char c = raw[i];
        if ((c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '.' || c == '_' || c == '-')
            out.push_back(c);
        else
            out.push_back('_');
    }
    while (!out.empty() && out[0] == '.')
        out.erase(0, 1);
    if (out.empty())
        out = "upload.bin";
    return out;
}

static std::string basename_from_uri(const std::string &uri_path)
{
    if (uri_path.empty())
        return "";
    std::size_t end = uri_path.size();
    while (end > 0 && uri_path[end - 1] == '/')
        --end;
    if (end == 0)
        return "";
    std::size_t slash = uri_path.rfind('/', end - 1);
    if (slash == std::string::npos)
        return uri_path.substr(0, end);
    return uri_path.substr(slash + 1, end - slash - 1);
}

std::string Client::sanitize_uri_path(const std::string &uri_path) const
{
    std::string path = uri_path;
    if (path.empty())
        return "/";
    if (path[0] != '/')
        path.insert(path.begin(), '/');

    std::string out;
    out.reserve(path.size());

    for (std::size_t i = 0; i < path.size(); ++i)
    {
        if (path[i] == '/')
        {
            out.push_back('/');
            while (i + 1 < path.size() && path[i + 1] == '/')
                ++i;
        }
        else
            out.push_back(path[i]);
    }

    return out.empty() ? "/" : out;
}

bool Client::save_uploaded_file(const location &loc, std::string &saved_path, int &error_code, std::string &error_message)
{
    if (body_file_path.empty() || !file_exists(body_file_path.c_str()))
    {
        error_code = 400;
        error_message = "Missing uploaded body data.";
        return false;
    }

    // 1. Get the upload store from location, or default to "/uploads"
    std::string storage_root = loc.upload_store;
    if (storage_root.empty())
        storage_root = "/uploads";

    // 2. Safe handle of server root
    if (matched_server && !matched_server->root.empty())
    {
        std::string server_root = stringTools::trim_trailing_slashes(matched_server->root);
        if (storage_root[0] != '/')
            storage_root = server_root + "/" + storage_root;
        else
            storage_root = server_root + storage_root;
    }

    storage_root = stringTools::trim_trailing_slashes(storage_root);

    // 3. Create the directory
    if (!ensure_dir_recursive(storage_root))
    {
        error_code = 500;
        error_message = "Cannot create upload directory";
        return false;
    }

    std::string raw_name;
    std::string extracted_body_path = body_file_path;

    std::map<std::string, std::string>::iterator ct = important_headers.find("Content-Type");
    bool is_multipart = (ct != important_headers.end() &&
                         ct->second.find("multipart/form-data") != std::string::npos);

    if (is_multipart)
    {
        std::string boundary = stringTools::extract_quoted_param(ct->second, "boundary");
        if (boundary.empty())
        {
            error_code = 400;
            error_message = "Missing multipart boundary.";
            return false;
        }

        std::ifstream in(body_file_path.c_str(), std::ios::binary);
        if (!in.is_open())
        {
            error_code = 500;
            error_message = "Failed to read upload temp file.";
            return false;
        }

        char buffer[8192];
        std::string body;
        body.reserve(content_length);
        while (in.read(buffer, sizeof(buffer)) || in.gcount() > 0)
            body.append(buffer, static_cast<std::size_t>(in.gcount()));
        in.close();

        std::string marker = "--" + boundary;
        std::size_t part_start = body.find(marker);
        if (part_start == std::string::npos)
        {
            error_code = 400;
            error_message = "Malformed multipart body: boundary not found.";
            return false;
        }

        part_start += marker.size();
        if (body.compare(part_start, 2, "\r\n") == 0)
            part_start += 2;

        std::size_t header_end = body.find("\r\n\r\n", part_start);
        if (header_end == std::string::npos)
        {
            error_code = 400;
            error_message = "Malformed multipart body: missing header terminator.";
            return false;
        }

        // Parse part headers to extract filename
        std::string part_headers = body.substr(part_start, header_end - part_start);
        std::istringstream header_stream(part_headers);
        std::string line;
        while (std::getline(header_stream, line))
        {
            if (!line.empty() && line[line.size() - 1] == '\r')
                line.erase(line.size() - 1);
            if (line.find("Content-Disposition:") == 0)
            {
                std::string part_cd = stringTools::trim_http_space(line.substr(20));
                std::string filename = stringTools::extract_quoted_param(part_cd, "filename");
                if (!filename.empty())
                    raw_name = basename_from_uri(filename);

            }
        }

        // Extract payload to a temp file
        std::size_t data_start = header_end + 4;
        std::size_t next_marker = body.find("\r\n" + marker, data_start);
        if (next_marker == std::string::npos || next_marker < data_start)
        {
            error_code = 400;
            error_message = "Malformed multipart body: missing closing boundary.";
            return false;
        }

        std::string payload = body.substr(data_start, next_marker - data_start);
        std::string payload_path = body_file_path + ".payload";
        std::ofstream out_payload(payload_path.c_str(), std::ios::binary | std::ios::trunc);
        if (!out_payload.is_open())
        {
            error_code = 500;
            error_message = "Failed to extract multipart payload.";
            return false;
        }
        out_payload.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        out_payload.close();
        extracted_body_path = payload_path;
    }
    else
    {
        // Raw body upload — use Content-Disposition filename if provided, else fallback
        if (ct != important_headers.end())
        {
            std::map<std::string, std::string>::iterator cd = important_headers.find("Content-Disposition");
            if (cd != important_headers.end())
            {
                std::string filename = stringTools::extract_quoted_param(cd->second, "filename");
                if (!filename.empty())
                    raw_name = basename_from_uri(filename);

            }
        }
    }

    // 4. Build final filename and move file into place
    if (raw_name.empty())
        raw_name = "upload.bin";

    std::string safe_name = sanitize_file_component(raw_name);
    std::ostringstream name_builder;
    name_builder << safe_name;
    std::string final_name = name_builder.str();
    std::string final_path = storage_root + "/" + final_name;

    // Try rename first (fast, same filesystem)
    if (::rename(extracted_body_path.c_str(), final_path.c_str()) == 0)
    {
        saved_path = final_path;
        if (extracted_body_path != body_file_path)
            std::remove(body_file_path.c_str());
        body_file_path.clear();
        return true;
    }

    // Fallback: cross-device copy + delete (rename fails across filesystems)
    if (errno == EXDEV)
    {
        std::ifstream src(extracted_body_path.c_str(), std::ios::binary);
        std::ofstream dst(final_path.c_str(), std::ios::binary | std::ios::trunc);
        if (!src.is_open() || !dst.is_open())
        {
            error_code = 500;
            error_message = "Failed to move uploaded file (cross-device).";
            return false;
        }
        dst << src.rdbuf();
        src.close();
        dst.close();
        if (dst.fail())
        {
            std::remove(final_path.c_str());
            error_code = 500;
            error_message = "Failed to write uploaded file to destination.";
            return false;
        }
        std::remove(extracted_body_path.c_str());
        if (extracted_body_path != body_file_path)
            std::remove(body_file_path.c_str());
        saved_path = final_path;
        body_file_path.clear();
        return true;
    }

    // rename failed for another reason
    error_code = 500;
    error_message = "Failed to save uploaded file.";
    return false;
}
