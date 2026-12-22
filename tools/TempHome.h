#pragma once

#include <cstdlib>
#include <filesystem>
#include <string>
#ifndef _WIN32
 #include <unistd.h>
#endif

struct TempHome
{
    TempHome()
    {
       #ifndef _WIN32
        std::string pattern = (std::filesystem::temp_directory_path() / "septima-XXXXXX").string();
        if (const char* made = mkdtemp (pattern.data()))
        {
            folder = made;
            setenv ("HOME", made, 1);
            setenv ("CFFIXED_USER_HOME", made, 1);
        }
        else
            std::abort();
       #endif
    }

    ~TempHome()
    {
        std::error_code ignored;
        if (! folder.empty()) std::filesystem::remove_all (folder, ignored);
    }

    TempHome (const TempHome&) = delete;
    TempHome& operator= (const TempHome&) = delete;

    std::filesystem::path folder;
};
