#pragma once

#include "Strings.h"
#include "Win32.h"

#include <string>

// The choices and the game in progress, kept between sessions in %APPDATA%\Go3D\Go3D.ini.
struct Settings {
    int theme = 0;
    int level = 2;
    int mode = 0;
    int boardSize = 9;    // for new games
    int handicap = 0;     // for new games
    bool coordinates = true;
    bool sound = true;
    bool panel = true;
    Language language = Language::English;
    bool hasWindow = false;
    RECT window{};
    bool maximized = false;
    std::string game; // in SGF

    static Settings Load();
    void Save() const;
};
