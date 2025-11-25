#include "utils.h"
#include <pwd.h>
#include <unistd.h>
#include <limits.h>
#include <ctime>
#include <cstring>

std::string getCurrentTimestamp()
{
    time_t now = time(nullptr);
    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&now));
    return std::string(buf);
}

std::string getPrompt() {
    struct passwd *pw = getpwuid(getuid());
    std::string user = pw ? pw->pw_name : "user";

    char host[256];
    gethostname(host, sizeof(host));

    char cwd[PATH_MAX];
    getcwd(cwd, sizeof(cwd));

    return user + "@" + host + ":" + std::string(cwd) + "> ";
}