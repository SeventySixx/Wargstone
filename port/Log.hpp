// Port addition: the log file, to know what happened on a player's computer.
#pragma once

#include <filesystem>

namespace wargstone::port {

// Writes every SDL_Log message (and still sends it to the console) to `folder`/wargstone.log; the log of the previous
// run becomes wargstone.old.log. Crashes and std::terminate are written too. The user's home folder is written as
// `~`, so the file can be sent without the account name. Lives as long as the program: the last line says it ended well.
class LogFile {
public:
    explicit LogFile(const std::filesystem::path& folder);  // empty: no file
    ~LogFile();
    LogFile(const LogFile&) = delete;
    LogFile& operator=(const LogFile&) = delete;
};

}  // namespace wargstone::port
