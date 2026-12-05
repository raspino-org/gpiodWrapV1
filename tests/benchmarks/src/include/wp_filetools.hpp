/**
* WebPi for your Raspberry project
*
* @file  wp_filetools.hpp
* @brief helper class for filesystem operations, MIME types and directory listing
* @category extension
* @type module
* 
* WebPi for beginners and those who prefer it!
* 
* @author Kay Donau
* @license GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007
* @copyright Copyright (C) 2026 Raspino-Projekt dev@raspino.org
*
* This file is part of the Raspino-Project.
* GitHub: https://github.com/raspino-org
*/

#pragma once

#include <string>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <map>
#include <vector>

namespace fs = std::filesystem;

class WPFILETOOLS {
public:
    
    WPFILETOOLS() = default;
    ~WPFILETOOLS() { }
    
    std::vector<std::string> readLines(const std::string& path, bool skipEmpty = true);
      
    std::string readText(const std::string& path);
    bool writeText(const std::string& path, const std::string& content);
    
    std::vector<char> readBinary(const std::string& path);
    bool writeBinary(const std::string& path, const std::vector<char>& data);
      
    void append(const std::string& path, const std::string& line);
    std::string mime(const std::string& path);
    std::vector<std::string> list(const std::string& dir);
    
    size_t size(const std::string& path);
    bool exists(const std::string& path);
    bool remove(const std::string& path);
    bool makeDir(const std::string& path);
};

/**************************************************************
* @brief   Reads a text file line by line into a vector of strings
* @param   path (string), skipEmpty (bool, default=true)
* @snippet std::vector<std::string> lines = ft.readLines("playlist.txt");
**************************************************************/
//auto playlists = ft.readLines(pl_file); 
//auto all_lines = ft.readLines(pl_file, false); 

inline std::vector<std::string> WPFILETOOLS::readLines(const std::string& path, bool skipEmpty) {
    if (!fs::exists(path) || fs::is_directory(path)) return {};
    
    std::ifstream f(path);
    if (!f) return {};

    std::vector<std::string> lines;
    std::string line;
    
    while (std::getline(f, line)) {
        if (skipEmpty && line.empty()) {
            continue;
        }
        lines.push_back(line);
    }
    
    return lines;
}


/**************************************************************
* @brief   Reads the entire content of a text file into a string
* @snippet std::string text = ft.readText("config.json");
**************************************************************/
inline std::string WPFILETOOLS::readText(const std::string& path) {
    if (!fs::exists(path) || fs::is_directory(path)) return "";
    std::ifstream f(path);
    if (!f) return "";
    
    std::stringstream buffer;
    buffer << f.rdbuf();
    return buffer.str();
}



/**************************************************************
* @brief   Writes text to a file
* @snippet ft.writeText("log.txt", "New Content\n");
**************************************************************/
inline bool WPFILETOOLS::writeText(const std::string& path, const std::string& content) {
    std::ofstream f(path);
    if (!f) return false;
    f << content;
    return true;
}



/**************************************************************
* @brief   Reads a file 1:1 as raw binary bytes
* @snippet std::vector<char> bytes = ft.readBinary("image.png");
**************************************************************/
inline std::vector<char> WPFILETOOLS::readBinary(const std::string& path) {
    if (!fs::exists(path) || fs::is_directory(path)) return {};
    
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return {};

    std::streamsize size = f.tellg();
    f.seekg(0, std::ios::beg);

    std::vector<char> buffer(size);
    if (f.read(buffer.data(), size)) {
        return buffer;
    }
    return {};
}


/**************************************************************
* @brief   Writes raw binary bytes to a file
* @snippet ft.writeBinary("output.bin", myBytesVector);
**************************************************************/
inline bool WPFILETOOLS::writeBinary(const std::string& path, const std::vector<char>& data) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    
    f.write(data.data(), data.size());
    return true;
}



/**************************************************************
* @brief   Appends a line of text to an existing file
* @param   path (string), line (string)
* @snippet ft.append("data.csv", "sensor_val,23.5");
* @return  void
**************************************************************/
inline void WPFILETOOLS::append(const std::string& path, const std::string& line) {
    std::ofstream f(path, std::ios::app);
    if (f) f << line << "\n";
}


/**************************************************************
* @brief   Returns the MIME type based on file extension
* @param   path (string)
* @snippet std::string type = ft.mime("index.html");
* @return  string (e.g. "text/html" or "application/octet-stream")
**************************************************************/
inline std::string WPFILETOOLS::mime(const std::string& path) {
    const std::map<std::string, std::string> mimes = {
        {".html", "text/html"}, {".css", "text/css"}, {".js", "application/javascript"},
        {".json", "application/json"}, {".png", "image/png"}, {".jpg", "image/jpeg"},
        {".svg", "image/svg+xml"}, {".ico", "image/x-icon"}, {".txt", "text/plain"}
    };
    std::string ext = fs::path(path).extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    auto it = mimes.find(ext);
    
    return (it != mimes.end()) ? it->second : "application/octet-stream";
}

/**************************************************************
* @brief   Returns the size of a file in bytes
* @param   path (string)
* @snippet size_t bytes = ft.size("image.png");
* @return  size_t (0 if file does not exist)
**************************************************************/
inline size_t WPFILETOOLS::size(const std::string& path) {
    return fs::exists(path) ? fs::file_size(path) : 0;
}

/**************************************************************
* @brief   Lists all filenames within a directory
* @param   dir (string)
* @snippet auto files = ft.list("/var/www/html");
* @return  vector<string>
**************************************************************/
inline std::vector<std::string> WPFILETOOLS::list(const std::string& dir) {
    std::vector<std::string> files;
    if (fs::exists(dir) && fs::is_directory(dir)) {
        for (const auto& entry : fs::directory_iterator(dir)) {
            files.push_back(entry.path().filename().string());
        }
    }

    return files;
}

/**************************************************************
* @brief   Checks if a file or directory exists
* @param   path (string)
* @snippet if(ft.exists("config.ini")) { ... }
* @return  bool
**************************************************************/
inline bool WPFILETOOLS::exists(const std::string& path) { return fs::exists(path); }
    
/**************************************************************
* @brief   Deletes a file or an empty directory
* @param   path (string)
* @snippet ft.remove("temp.tmp");
* @return  bool (true on success)
**************************************************************/
inline bool WPFILETOOLS::remove(const std::string& path) { return fs::remove(path); }

/**************************************************************
* @brief   Creates a directory (and all missing parent directories)
* @param   path (string)
* @snippet ft.makeDir("/home/pi/logs/2024");
* @return  bool (true on success)
**************************************************************/
inline bool WPFILETOOLS::makeDir(const std::string& path) {
    return fs::create_directories(path);
}