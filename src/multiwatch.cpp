#include "multiwatch.h"
#include "gui.h"
#include "utils.h"
#include <signal.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sstream>
#include <cstring>
#include <FL/Fl.H>

extern std::vector<TabState *> tabList;

MultiWatchData *activeMultiWatch = nullptr;

void cleanupMultiWatch(TabState *tab)
{
    if (!tab || !tab->multiWatchActive)
        return;

    if (activeMultiWatch && activeMultiWatch->tab == tab)
    {
        activeMultiWatch->running = false;
    }

    for (pid_t pid : tab->multiWatchPids)
    {
        if (pid > 0)
        {
            kill(pid, SIGTERM);
            usleep(10000);
            int status;
            if (waitpid(pid, &status, WNOHANG) == 0)
            {
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
            }
        }
    }

    for (const std::string &file : tab->multiWatchFiles)
    {
        unlink(file.c_str());
    }

    tab->multiWatchPids.clear();
    tab->multiWatchFiles.clear();
    tab->multiWatchActive = false;

    if (activeMultiWatch && activeMultiWatch->tab == tab)
    {
        Fl::remove_timeout(multiWatchMonitor, activeMultiWatch);
        delete activeMultiWatch;
        activeMultiWatch = nullptr;
    }
}

std::vector<std::string> parseMultiWatch(const std::string &input, int &interval)
{
    std::vector<std::string> commands;
    interval = 3;
    
    size_t pos = input.find("multiWatch");
    if (pos == std::string::npos)
        return commands;

    std::string args = input.substr(pos + 10);
    
    size_t nPos = args.find("-n");
    if (nPos != std::string::npos)
    {
        size_t numStart = nPos + 2;
        while (numStart < args.length() && isspace(args[numStart]))
            numStart++;
        
        std::string numStr;
        while (numStart < args.length() && isdigit(args[numStart]))
        {
            numStr += args[numStart];
            numStart++;
        }
        
        if (!numStr.empty())
        {
            interval = stoi(numStr);
            if (interval < 1)
                interval = 3;
        }
        
        args = args.substr(0, nPos) + args.substr(numStart);
    }
    
    size_t start = args.find('[');
    size_t end = args.rfind(']');

    if (start == std::string::npos || end == std::string::npos)
        return commands;

    std::string content = args.substr(start + 1, end - start - 1);
    bool inQuote = false;
    std::string current;

    for (size_t i = 0; i < content.length(); i++)
    {
        char c = content[i];
        if (c == '"')
        {
            inQuote = !inQuote;
        }
        else if (c == ',' && !inQuote)
        {
            if (!current.empty())
            {
                while (!current.empty() && isspace(current[0]))
                    current.erase(0, 1);
                while (!current.empty() && isspace(current.back()))
                    current.pop_back();
                if (!current.empty())
                    commands.push_back(current);
                current.clear();
            }
        }
        else
        {
            current += c;
        }
    }

    if (!current.empty())
    {
        while (!current.empty() && isspace(current[0]))
            current.erase(0, 1);
        while (!current.empty() && isspace(current.back()))
            current.pop_back();
        if (!current.empty())
            commands.push_back(current);
    }

    return commands;
}

void multiWatchMonitor(void *data)
{
    MultiWatchData *mwd = static_cast<MultiWatchData *>(data);
    if (!mwd || !mwd->running || !mwd->tab)
    {
        Fl::remove_timeout(multiWatchMonitor, data);
        return;
    }

    bool tabValid = false;
    for (TabState *t : tabList)
    {
        if (t == mwd->tab)
        {
            tabValid = true;
            break;
        }
    }

    if (!tabValid || !mwd->tab->multiWatchActive)
    {
        Fl::remove_timeout(multiWatchMonitor, data);
        return;
    }

    std::string output;
    bool hasNewData = false;

    for (size_t i = 0; i < mwd->tempFiles.size(); i++)
    {
        struct stat st;
        if (stat(mwd->tempFiles[i].c_str(), &st) == 0)
        {
            if (st.st_size > mwd->fileOffsets[i])
            {
                int fd = open(mwd->tempFiles[i].c_str(), O_RDONLY);
                if (fd >= 0)
                {
                    lseek(fd, mwd->fileOffsets[i], SEEK_SET);
                    char buffer[4096];
                    ssize_t bytes = read(fd, buffer, sizeof(buffer) - 1);
                    if (bytes > 0)
                    {
                        buffer[bytes] = '\0';
                        output += "\"" + mwd->commands[i] + "\" , " + getCurrentTimestamp() + ":\n";
                        output += "----------------------------------------------------\n";
                        output += std::string(buffer);
                        if (buffer[bytes - 1] != '\n')
                            output += "\n";
                        output += "----------------------------------------------------\n";
                        hasNewData = true;
                        mwd->fileOffsets[i] = st.st_size;
                    }
                    close(fd);
                }
            }
        }
    }

    if (hasNewData && mwd->tab)
    {
        std::string old = mwd->tab->output->value();
        old += output;

        mwd->tab->output->value(old.c_str());
        mwd->tab->output->position(mwd->tab->output->size());
    }

    bool allDone = true;
    for (pid_t pid : mwd->childPids)
    {
        int status;
        pid_t result = waitpid(pid, &status, WNOHANG);
        if (result == 0)
        {
            allDone = false;
        }
    }

    if (allDone)
    {
        mwd->running = false;
        if (mwd->tab)
        {
            std::string old = mwd->tab->output->value();
            old += "\n[multiWatch completed]\n";
            mwd->tab->output->value(old.c_str());
            mwd->tab->output->position(mwd->tab->output->size());
            cleanupMultiWatch(mwd->tab);
        }
        Fl::remove_timeout(multiWatchMonitor, data);
        return;
    }

    Fl::repeat_timeout(0.1, multiWatchMonitor, data);
}

void executeMultiWatch(TabState *tab, const std::vector<std::string> &commands, int interval)
{
    if (commands.empty())
        return;

    cleanupMultiWatch(tab);

    MultiWatchData *mwd = new MultiWatchData();
    mwd->tab = tab;
    mwd->commands = commands;
    mwd->running = true;
    mwd->interval = interval;
    activeMultiWatch = mwd;

    for (size_t i = 0; i < commands.size(); i++)
    {
        std::string tempFile = ".temp." + std::to_string(getpid()) + "_" + std::to_string(i) + ".txt";
        mwd->tempFiles.push_back(tempFile);
        mwd->fileOffsets.push_back(0);

        pid_t pid = fork();
        if (pid == 0)
        {
            while (true)
            {
                int fd = open(tempFile.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0644);
                if (fd < 0)
                {
                    perror("open temp file");
                    exit(1);
                }

                dup2(fd, STDOUT_FILENO);
                dup2(fd, STDERR_FILENO);
                close(fd);

                std::istringstream iss(commands[i]);
                std::string token;
                std::vector<char *> args;
                while (iss >> token)
                    args.push_back(strdup(token.c_str()));
                args.push_back(nullptr);

                pid_t execPid = fork();
                if (execPid == 0)
                {
                    execvp(args[0], args.data());
                    perror("execvp");
                    exit(1);
                }
                else
                {
                    int status;
                    waitpid(execPid, &status, 0);
                }

                for (char *arg : args)
                {
                    if (arg)
                        free(arg);
                }

                sleep(interval);
            }
            exit(0);
        }
        else if (pid > 0)
        {
            mwd->childPids.push_back(pid);
            tab->multiWatchPids.push_back(pid);
            tab->multiWatchFiles.push_back(tempFile);
        }
    }

    tab->multiWatchActive = true;

    std::string old = tab->output->value();
    old += "[multiWatch started with " + std::to_string(commands.size()) + " command(s)]\n";
    old += "[Interval: " + std::to_string(interval) + " seconds]\n";
    old += "[Press Ctrl+C to stop]\n\n";
    tab->output->value(old.c_str());
    tab->output->position(tab->output->size());


    Fl::add_timeout(0.1, multiWatchMonitor, mwd);
}