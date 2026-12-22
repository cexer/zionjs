#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <vector>
#include <memory>
#include "zionjs.h"
#include "pugixml.hpp"

namespace fs = std::filesystem;

struct ZionJSInspector;
struct Preview {
    ZionJSInspector* inspector = nullptr;
    fs::path file;
    ZionJSWindow* window = nullptr;
    HWND hwnd = nullptr;
    std::string replies, tree;
    pugi::xml_document xml;
    std::vector<pugi::xml_node> nodes;
    bool picking = false;
    void parse(const std::string& data);
    void load(const fs::path& entry, const fs::path& mock);
    std::string source(int index) const;
    std::string evaluate(const std::string& code) const;
};

class Watch {
    std::vector<HANDLE> handles;
public:
    ~Watch() { clear(); }
    void clear();
    void add(const fs::path& folder);
    bool changed();
};

std::string quote(const std::string& value);
std::string readText(const fs::path& file);
