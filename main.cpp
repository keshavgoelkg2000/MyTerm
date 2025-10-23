#include <Fl/Fl.H>
#include <FL/Fl_Window.H>
#include <FL/Fl_Tabs.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Multiline_Output.H>
#include <Fl/Fl_Input.H>
#include <Fl/Fl_Multiline_Input.H>
#include <Fl/Fl_Button.H>
#include <Fl/fl_draw.H>
#include <FL/fl_ask.H>
#include <FL/Fl_Scroll.H>
#include <FL/Fl_Color_Chooser.H>

#include <unistd.h>
#include <pwd.h>
#include <limits.h>
#include <signal.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <locale.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <errno.h>

#include <string>
#include <iostream>
#include <sstream>
#include <vector>
#include <ctime>
#include <cstring>
#include <fstream>
#include <algorithm>
#include <dirent.h>

using namespace std;

// Forward declarations
struct TabState;
void handleAutocomplete(TabState *tab);

class MyInput : public Fl_Input
{
public:
    using Fl_Input::Fl_Input;
    int handle(int event) override
    {
        if (event == FL_KEYDOWN)
        {
            int key = Fl::event_key();
            unsigned state = Fl::event_state();
            
            // Handle Tab key for autocomplete
            if (key == FL_Tab)
            {
                // Get the callback data
                if (user_data())
                {
                    TabState *tab = static_cast<TabState *>(user_data());
                    handleAutocomplete(tab);
                }
                return 1;
            }
            
            if ((state & FL_CTRL) && key == 'a')
            {
                const char *val = value();
                const char *dollarPos = strchr(val, '>');
                if (dollarPos)
                {
                    int pos = (dollarPos - val) + 2;
                    position(pos);
                }
                else
                {
                    position(0);
                }
                return 1;
            }
            if ((state & FL_CTRL) && key == 'e')
            {
                int len = strlen(value());
                position(len);
                return 1;
            }
        }

        return Fl_Input::handle(event);
    }
};

struct TabState
{
    Fl_Group *tabGroup;
    Fl_Multiline_Output *output;
    MyInput *input;
    Fl_Button *closeBtn;

    pid_t childPid = -1;
    int pipefd = -1;
    string mlBuf;
    int tabIndex;
    bool continueML = false;
    vector<pid_t> multiWatchPids;
    vector<string> multiWatchFiles;
    bool multiWatchActive = false;
    bool searchMode = false;
    string searchPrompt;
    string outputBuffer;
    bool autocompleteMode = false;
    vector<string> autocompleteOptions;
    string autocompletePrefix;
};

struct MultiWatchData
{
    vector<pid_t> childPids;
    vector<string> commands;
    vector<string> tempFiles;
    vector<int> fileFds;
    vector<off_t> fileOffsets;
    TabState *tab;
    bool running;
    int interval;
};

int shortcuts(int event);
void handleEnter(Fl_Widget *w, void *data);
void pipes(string &cmd);
void startCommand(TabState *tab, string &cmd);
TabState *newTab(const char *label);
vector<string> splitPipe(string &cmd);
void redirect(string &cmd);
void onTabChange(Fl_Widget *, void *);
void onNewTab(Fl_Widget *, void *);
void onCloseTab(Fl_Widget *, void *);
vector<string> parseMultiWatch(const string &input, int &interval);
void executeMultiWatch(TabState *tab, const vector<string> &commands, int interval);
void cleanupMultiWatch(TabState *tab);
string getCurrentTimestamp();
void multiWatchMonitor(void *data);
void saveToHistory(const string &cmd);
vector<string> loadHistory();
void showHistory(TabState *tab);
string searchHistory(const string &searchTerm);
string longestCommonSubstring(const string &s1, const string &s2);
string getPrompt();
void checkCommandOutput(void *data);
vector<string> getMatchingFiles(const string &prefix);
string longestCommonPrefix(const vector<string> &files);
void handleAutocomplete(TabState *tab);

Fl_Tabs *tabs;
Fl_Button *newTabBtn;
Fl_Button *closeTabBtn;
vector<TabState *> tabList;
Fl_Window *mainWindow;
int currentTab = 0;
string historyFile;
const int MAX_HISTORY = 10000;
MultiWatchData *activeMultiWatch = nullptr;
string prompt;

string getCurrentTimestamp()
{
    time_t now = time(nullptr);
    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&now));
    return string(buf);
}

string getPrompt() {
    struct passwd *pw = getpwuid(getuid());
    string user = pw ? pw->pw_name : "user";

    char host[256];
    gethostname(host, sizeof(host));

    char cwd[PATH_MAX];
    getcwd(cwd, sizeof(cwd));

    return user + "@" + host + ":" + string(cwd) + "> ";
}

vector<string> getMatchingFiles(const string &prefix)
{
    vector<string> matches;
    DIR *dir = opendir(".");
    
    if (!dir)
        return matches;
    
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr)
    {
        string filename = entry->d_name;
        
        // Skip . and ..
        if (filename == "." || filename == "..")
            continue;
        
        // Check if filename starts with prefix
        if (prefix.empty() || filename.substr(0, prefix.length()) == prefix)
        {
            matches.push_back(filename);
        }
    }
    
    closedir(dir);
    sort(matches.begin(), matches.end());
    return matches;
}

string longestCommonPrefix(const vector<string> &files)
{
    if (files.empty())
        return "";
    
    if (files.size() == 1)
        return files[0];
    
    string prefix = files[0];
    
    for (size_t i = 1; i < files.size(); i++)
    {
        size_t j = 0;
        while (j < prefix.length() && j < files[i].length() && prefix[j] == files[i][j])
        {
            j++;
        }
        prefix = prefix.substr(0, j);
        
        if (prefix.empty())
            break;
    }
    
    return prefix;
}

void handleAutocomplete(TabState *tab)
{
    string inputValue = tab->input->value();
    string cmd;
    
    // Extract command part (after prompt)
    if (inputValue.length() > prompt.length())
    {
        cmd = inputValue.substr(prompt.length());
    }
    else
    {
        return;
    }
    
    // Find the last word (potential filename)
    size_t lastSpace = cmd.rfind(' ');
    string beforeLastWord = "";
    string lastWord = cmd;
    
    if (lastSpace != string::npos)
    {
        beforeLastWord = cmd.substr(0, lastSpace + 1);
        lastWord = cmd.substr(lastSpace + 1);
    }
    
    // Get matching files
    vector<string> matches = getMatchingFiles(lastWord);
    
    if (matches.empty())
    {
        // No matches - do nothing
        return;
    }
    else if (matches.size() == 1)
    {
        // Single match - autocomplete directly
        string newInput = prompt + beforeLastWord + matches[0];
        tab->input->value(newInput.c_str());
        tab->input->position(newInput.length());
    }
    else
    {
        // Multiple matches - find longest common prefix
        string commonPrefix = longestCommonPrefix(matches);
        
        if (commonPrefix.length() > lastWord.length())
        {
            // We can complete more
            string newInput = prompt + beforeLastWord + commonPrefix;
            tab->input->value(newInput.c_str());
            tab->input->position(newInput.length());
        }
        
        // Show options and wait for user selection
        string old = tab->output->value();
        old += "\nMatching files:\n";
        for (size_t i = 0; i < matches.size(); i++)
        {
            old += "  " + to_string(i + 1) + ". " + matches[i] + "\n";
        }
        old += "Enter number to select (or continue typing): ";
        tab->output->value(old.c_str());
        
        // Store autocomplete state
        tab->autocompleteMode = true;
        tab->autocompleteOptions = matches;
        tab->autocompletePrefix = beforeLastWord;
    }
}

void saveToHistory(const string &cmd)
{
    if (cmd.empty() || cmd == "history")
        return;

    vector<string> history = loadHistory();
    history.push_back(cmd);
    
    if (history.size() > MAX_HISTORY)
    {
        history.erase(history.begin(), history.begin() + (history.size() - MAX_HISTORY));
    }
    
    ofstream file(historyFile, ios::trunc);
    if (file.is_open())
    {
        for (const string &line : history)
        {
            file << line << "\n";
        }
        file.close();
    }
}

vector<string> loadHistory()
{
    vector<string> history;
    ifstream file(historyFile);
    if (file.is_open())
    {
        string line;
        while (getline(file, line))
        {
            if (!line.empty())
                history.push_back(line);
        }
        file.close();
    }
    return history;
}

void showHistory(TabState *tab)
{
    vector<string> history = loadHistory();
    string output;
    
    int start = max(0, (int)history.size() - 1000);
    int lineNum = start + 1;
    
    for (int i = start; i < (int)history.size(); i++)
    {
        output += to_string(lineNum) + "  " + history[i] + "\n";
        lineNum++;
    }
    
    if (output.empty())
        output = "No history available\n";
    
    string old = tab->output->value();
    old += output;
    tab->output->value(old.c_str());
}

string longestCommonSubstring(const string &s1, const string &s2)
{
    int m = s1.length();
    int n = s2.length();
    int maxLen = 0;
    int endIndex = 0;
    
    vector<vector<int>> dp(m + 1, vector<int>(n + 1, 0));
    
    for (int i = 1; i <= m; i++)
    {
        for (int j = 1; j <= n; j++)
        {
            if (s1[i - 1] == s2[j - 1])
            {
                dp[i][j] = dp[i - 1][j - 1] + 1;
                if (dp[i][j] > maxLen)
                {
                    maxLen = dp[i][j];
                    endIndex = i - 1;
                }
            }
        }
    }
    
    if (maxLen > 0)
        return s1.substr(endIndex - maxLen + 1, maxLen);
    return "";
}

string searchHistory(const string &searchTerm)
{
    vector<string> history = loadHistory();
    string result;
    
    for (int i = history.size() - 1; i >= 0; i--)
    {
        if (history[i] == searchTerm)
        {
            return history[i];
        }
    }
    
    struct MatchInfo {
        string command;
        int matchLen;
        int historyIndex;
    };
    
    vector<MatchInfo> allMatches;
    int maxMatchLen = 0;
    
    for (int i = history.size() - 1; i >= 0; i--)
    {
        string lcs = longestCommonSubstring(searchTerm, history[i]);
        int len = lcs.length();
        
        if (len > 2)
        {
            allMatches.push_back({history[i], len, i});
            if (len > maxMatchLen)
            {
                maxMatchLen = len;
            }
        }
    }
    
    if (allMatches.empty())
    {
        return "No match for search term in history";
    }
    
    vector<string> bestMatches;
    for (const auto &match : allMatches)
    {
        if (match.matchLen == maxMatchLen)
        {
            bool isDuplicate = false;
            for (const string &existing : bestMatches)
            {
                if (existing == match.command)
                {
                    isDuplicate = true;
                    break;
                }
            }
            if (!isDuplicate)
            {
                bestMatches.push_back(match.command);
            }
        }
    }
    
    if (bestMatches.size() == 1)
    {
        return bestMatches[0];
    }
    else
    {
        result = "Multiple commands found with longest substring match (length: " + to_string(maxMatchLen) + "):\n";
        for (size_t i = 0; i < bestMatches.size(); i++)
        {
            result += "  " + to_string(i + 1) + ". " + bestMatches[i] + "\n";
        }
        return result;
    }
}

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

    for (const string &file : tab->multiWatchFiles)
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

vector<string> parseMultiWatch(const string &input, int &interval)
{
    vector<string> commands;
    interval = 3;
    
    size_t pos = input.find("multiWatch");
    if (pos == string::npos)
        return commands;

    string args = input.substr(pos + 10);
    
    size_t nPos = args.find("-n");
    if (nPos != string::npos)
    {
        size_t numStart = nPos + 2;
        while (numStart < args.length() && isspace(args[numStart]))
            numStart++;
        
        string numStr;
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

    if (start == string::npos || end == string::npos)
        return commands;

    string content = args.substr(start + 1, end - start - 1);
    bool inQuote = false;
    string current;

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

    string output;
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
                        output += string(buffer);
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
        string old = mwd->tab->output->value();
        old += output;
        mwd->tab->output->value(old.c_str());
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
            string old = mwd->tab->output->value();
            old += "\n[multiWatch completed]\n";
            mwd->tab->output->value(old.c_str());
            cleanupMultiWatch(mwd->tab);
        }
        Fl::remove_timeout(multiWatchMonitor, data);
        return;
    }

    Fl::repeat_timeout(0.1, multiWatchMonitor, data);
}

void executeMultiWatch(TabState *tab, const vector<string> &commands, int interval)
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
        string tempFile = ".temp." + to_string(getpid()) + "_" + to_string(i) + ".txt";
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

                istringstream iss(commands[i]);
                string token;
                vector<char *> args;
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

    string old = tab->output->value();
    old += "[multiWatch started with " + to_string(commands.size()) + " command(s)]\n";
    old += "[Interval: " + to_string(interval) + " seconds]\n";
    old += "[Press Ctrl+C to stop]\n\n";
    tab->output->value(old.c_str());

    Fl::add_timeout(0.1, multiWatchMonitor, mwd);
}

void checkCommandOutput(void *data)
{
    TabState *tab = static_cast<TabState *>(data);
    
    // Verify tab is still valid
    bool tabValid = false;
    for (TabState *t : tabList)
    {
        if (t == tab)
        {
            tabValid = true;
            break;
        }
    }
    
    if (!tabValid || tab->childPid <= 0 || tab->pipefd < 0)
    {
        Fl::remove_timeout(checkCommandOutput, data);
        return;
    }

    // Try to read from pipe (non-blocking)
    char buffer[4096];
    ssize_t bytes = read(tab->pipefd, buffer, sizeof(buffer) - 1);
    
    if (bytes > 0)
    {
        buffer[bytes] = '\0';
        tab->outputBuffer += string(buffer);
        
        // Update display
        string old = tab->output->value();
        old += string(buffer);
        tab->output->value(old.c_str());
    }
    else if (bytes == 0)
    {
        // EOF - command finished
        close(tab->pipefd);
        tab->pipefd = -1;
        
        int status;
        waitpid(tab->childPid, &status, 0);
        tab->childPid = -1;
        
        // Re-enable input
        tab->input->value(prompt.c_str());
        tab->input->activate();
        
        Fl::remove_timeout(checkCommandOutput, data);
        return;
    }
    else if (errno != EAGAIN && errno != EWOULDBLOCK)
    {
        // Error
        close(tab->pipefd);
        tab->pipefd = -1;
        tab->childPid = -1;
        tab->input->activate();
        Fl::remove_timeout(checkCommandOutput, data);
        return;
    }
    
    // Check if process is still running
    int status;
    pid_t result = waitpid(tab->childPid, &status, WNOHANG);
    if (result != 0)
    {
        // Process finished
        if (tab->pipefd >= 0)
        {
            close(tab->pipefd);
            tab->pipefd = -1;
        }
        tab->childPid = -1;
        tab->input->value(prompt.c_str());
        tab->input->activate();
        Fl::remove_timeout(checkCommandOutput, data);
        return;
    }
    
    // Schedule next check
    Fl::repeat_timeout(0.05, checkCommandOutput, data);
}

void startCommand(TabState *tab, string &cmd)
{
    int pipefd[2];
    if (pipe(pipefd) != 0)
    {
        string old = tab->output->value();
        old += "Error: Failed to create pipe\n";
        tab->output->value(old.c_str());
        return;
    }
    
    // Make read end non-blocking
    int flags = fcntl(pipefd[0], F_GETFL, 0);
    fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);

    pid_t pid = fork();
    if (pid == 0)
    {
        // Child process
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[1]);

        // Handle pipes
        if (cmd.find('|') != string::npos)
        {
            pipes(cmd);
        }

        // Handle redirection
        if (cmd.find('>') != string::npos || cmd.find('<') != string::npos)
        {
            redirect(cmd);
        }
        
        istringstream iss(cmd);
        string token;
        vector<char *> args;
        while (iss >> token)
            args.push_back(strdup(token.c_str()));
        args.push_back(nullptr);

        execvp(args[0], args.data());
        perror("execvp");
        exit(1);
    }
    else if (pid > 0)
    {
        // Parent process
        close(pipefd[1]);
        tab->childPid = pid;
        tab->pipefd = pipefd[0];
        tab->outputBuffer.clear();
        
        // Start monitoring output
        Fl::add_timeout(0.05, checkCommandOutput, tab);
    }
    else
    {
        close(pipefd[0]);
        close(pipefd[1]);
        string old = tab->output->value();
        old += "Error: Failed to fork process\n";
        tab->output->value(old.c_str());
    }
}

int shortcuts(int event)
{
    if (event == FL_SHORTCUT)
    {
        unsigned state = Fl::event_state();
        int key = Fl::event_key();

        if ((state & FL_CTRL) && key == 't')
        {
            onNewTab(nullptr, nullptr);
            return 1;
        }

        if ((state & FL_CTRL) && key == 'q')
        {
            onCloseTab(nullptr, nullptr);
            return 1;
        }

        if ((state & FL_CTRL) && (state & FL_SHIFT) && key == 'c')
        {
            if (currentTab >= 0 && currentTab < (int)tabList.size())
            {
                Fl::copy(tabList[currentTab]->output->value(),
                         strlen(tabList[currentTab]->output->value()), 1);
            }
            return 1;
        }

        if ((state & FL_CTRL) && (state & FL_SHIFT) && key == 'v')
        {
            if (currentTab >= 0 && currentTab < (int)tabList.size())
            {
                const char *clip = Fl::event_text();
                if (clip)
                {
                    std::string newText = std::string(tabList[currentTab]->input->value()) + clip;
                    tabList[currentTab]->input->value(newText.c_str());
                }
            }
            return 1;
        }

        if ((state & FL_CTRL) && key == 'c')
        {
            if (currentTab >= 0 && currentTab < (int)tabList.size())
            {
                TabState *tab = tabList[currentTab];
                
                if (tab->multiWatchActive)
                {
                    string old = tab->output->value();
                    old += "\n[multiWatch interrupted by user]\n";
                    tab->output->value(old.c_str());
                    cleanupMultiWatch(tab);
                    tab->input->value(prompt.c_str());
                    tab->input->activate();
                    return 1;
                }

                pid_t pid = tab->childPid;
                if (pid > 0)
                {
                    kill(pid, SIGINT);
                    string old = tab->output->value();
                    old += "^C\n";
                    tab->output->value(old.c_str());
                }
            }
            return 1;
        }

        if ((state & FL_CTRL) && key == 'z')
        {
            if (currentTab >= 0 && currentTab < (int)tabList.size())
            {
                TabState *tab = tabList[currentTab];
                
                if (tab->multiWatchActive)
                {
                    string old = tab->output->value();
                    old += "\n[Cannot suspend multiWatch - use Ctrl+C to stop]\n";
                    tab->output->value(old.c_str());
                    return 1;
                }
                
                pid_t pid = tab->childPid;
                if (pid > 0)
                {
                    kill(pid, SIGTSTP);
                    string old = tab->output->value();
                    old += "\n[Process suspended with SIGTSTP]\n";
                    tab->output->value(old.c_str());
                    
                    // Clean up pipe
                    if (tab->pipefd >= 0)
                    {
                        close(tab->pipefd);
                        tab->pipefd = -1;
                    }
                    Fl::remove_timeout(checkCommandOutput, tab);
                    tab->childPid = -1;
                    tab->input->value(prompt.c_str());
                    tab->input->activate();
                }
            }
            return 1;
        }

        if ((state & FL_CTRL) && key == 'r')
        {
            if (currentTab >= 0 && currentTab < (int)tabList.size())
            {
                TabState *tab = tabList[currentTab];
                tab->searchMode = true;
                tab->searchPrompt = "";
                tab->input->value("(reverse-i-search): ");
                string old = tab->output->value();
                old += "\n[Reverse history search - type search term and press Enter]\n";
                tab->output->value(old.c_str());
            }
            return 1;
        }
    }
    return 0;
}

void handleEnter(Fl_Widget *w, void *data)
{
    TabState *tab = static_cast<TabState *>(data);
    string cmd = tab->input->value();

    // Handle autocomplete selection mode
    if (tab->autocompleteMode)
    {
        string selection = cmd.substr(prompt.length());
        
        // Try to parse as number
        try
        {
            int choice = stoi(selection);
            if (choice >= 1 && choice <= (int)tab->autocompleteOptions.size())
            {
                // Valid selection
                string selectedFile = tab->autocompleteOptions[choice - 1];
                string newInput = prompt + tab->autocompletePrefix + selectedFile;
                tab->input->value(newInput.c_str());
                tab->input->position(newInput.length());
                
                tab->autocompleteMode = false;
                tab->autocompleteOptions.clear();
                tab->autocompletePrefix.clear();
                return;
            }
        }
        catch (...)
        {
            // Not a number, treat as regular command
        }
        
        // If we reach here, user didn't select a number
        tab->autocompleteMode = false;
        tab->autocompleteOptions.clear();
        tab->autocompletePrefix.clear();
    }

    if (tab->searchMode)
    {
        string searchTerm = cmd.substr(20);
        tab->searchMode = false;
        
        string old = tab->output->value();
        old += "(reverse-i-search): " + searchTerm + "\n";
        
        string result = searchHistory(searchTerm);
        old += result + "\n";
        
        tab->output->value(old.c_str());
        tab->input->value(prompt.c_str());
        return;
    }

    if (tab->continueML)
    {
        cmd = cmd.substr(2);
    }
    else
    {
        cmd = cmd.substr(prompt.length());
    }

    if (cmd.empty())
    {
        return;
    }

    while (!cmd.empty() && isspace(cmd.back()))
        cmd.pop_back();

    if (!cmd.empty() && cmd.back() == '\\')
    {
        cmd.pop_back();
        tab->mlBuf += cmd + " ";
        string old = tab->output->value();

        if (!tab->continueML)
        {
            old += prompt + cmd + "\\\n";
            tab->continueML = true;
        }
        else
        {
            old += "> " + cmd + "\\\n";
        }
        tab->input->value("> ");
        tab->output->value(old.c_str());
        return;
    }

    cmd = tab->mlBuf + cmd;
    tab->mlBuf.clear();
    string old = tab->output->value();
    if (!tab->continueML)
        old += prompt + cmd + "\n";
    tab->continueML = false;
    tab->output->value(old.c_str());

    saveToHistory(cmd);

    if (cmd == "history")
    {
        showHistory(tab);
        tab->input->value(prompt.c_str());
        return;
    }

    if (cmd.find("multiWatch") != string::npos)
    {
        int interval = 3;
        vector<string> commands = parseMultiWatch(cmd, interval);
        if (commands.empty())
        {
            old = tab->output->value();
            old += "Error: Invalid multiWatch syntax\n";
            old += "Usage: multiWatch [-n seconds] [\"cmd1\", \"cmd2\", \"cmd3\", ...]\n";
            old += "Example: multiWatch -n 5 [\"ls -l\", \"date\", \"echo hello\"]\n";
            tab->output->value(old.c_str());
        }
        else
        {
            executeMultiWatch(tab, commands, interval);
        }
        tab->input->value(prompt.c_str());
        return;
    }
    
    if (cmd.substr(0, 2) == "cd")
    {
        string dir = "";
        if (cmd.length() > 2)
            dir = cmd.substr(3);
        if (dir.empty())
            dir = getenv("HOME");
        
        if (dir[0] == '~')
        {
            const char *home = getenv("HOME");
            if (home)
                dir = string(home) + dir.substr(1);
        }
        
        int ret = chdir(dir.c_str());
        if (ret != 0)
        {
            old = tab->output->value();
            old += "cd: " + dir + ": No such file or directory\n";
            tab->output->value(old.c_str());
        }
        prompt = getPrompt();
        tab->input->value(prompt.c_str());
        return;
    }

    // Disable input while command is running
    tab->input->deactivate();
    
    // Start command execution
    startCommand(tab, cmd);
}

void onTabChange(Fl_Widget *w, void *data)
{
    Fl_Tabs *t = static_cast<Fl_Tabs *>(w);
    Fl_Widget *child = t->value();
    for (size_t i = 0; i < tabList.size(); i++)
    {
        if (tabList[i]->tabGroup == child)
        {
            currentTab = i;
            break;
        }
    }
}

void onNewTab(Fl_Widget *w, void *data)
{
    string label = "     Tab     ";
    tabs->begin();
    newTab(label.c_str());
    tabs->end();
    tabs->redraw();
}

void onCloseTab(Fl_Widget *w, void *data)
{
    if (tabList.size() == 1)
    {
        fl_alert("Cannot close the last tab!");
        return;
    }
    Fl_Widget *active = tabs->value();
    for (size_t i = 0; i < tabList.size(); ++i)
    {
        if (tabList[i]->tabGroup == active)
        {
            currentTab = i;
            break;
        }
    }
    if (tabList.size() > 1 && currentTab >= 0 && currentTab < (int)tabList.size())
    {
        TabState *tab = tabList[currentTab];
        
        if (tab->multiWatchActive)
        {
            cleanupMultiWatch(tab);
        }
        
        if (tab->childPid > 0)
        {
            kill(tab->childPid, SIGKILL);
            waitpid(tab->childPid, nullptr, 0);
        }
        
        if (tab->pipefd >= 0)
        {
            close(tab->pipefd);
        }
        
        Fl::remove_timeout(checkCommandOutput, tab);
        
        tabs->remove(tab->tabGroup);
        Fl_Group *grp = tab->tabGroup;
        tabList.erase(tabList.begin() + currentTab);
        
        if (currentTab > 0)
            currentTab--;
        else if (currentTab >= (int)tabList.size())
            currentTab = tabList.size() - 1;
            
        delete grp;
        delete tab;
        
        tabs->redraw();
        mainWindow->redraw();
    }
}

TabState *newTab(const char *label)
{
    TabState *tab = new TabState();
    tab->tabGroup = new Fl_Group(10, 40, mainWindow->w()-20, mainWindow->h()-50, strdup(label));
    tab->tabGroup->begin();

    tab->output = new Fl_Multiline_Output(20, 60, tab->tabGroup->w() - 20, tab->tabGroup->h()- 100);
    tab->output->box(FL_FLAT_BOX);
    tab->output->textfont(FL_COURIER);
    tab->output->color(fl_rgb_color(48, 10, 36));
    tab->output->selection_color(fl_rgb_color(80, 40, 80));
    tab->output->textcolor(FL_WHITE);
    tab->output->textsize(14);
    
    tab->input = new MyInput(20, mainWindow->h()-80, tab->tabGroup->w()-20, 30);
    // tab->input->textfont(FL_FREE_FONT);
    tab->input->value(prompt.c_str());
    tab->input->color(fl_rgb_color(48, 10, 36));
    tab->input->textcolor(FL_WHITE);
    tab->input->box(FL_BORDER_BOX);
    tab->input->textfont(FL_COURIER);
    tab->input->textsize(14);
    tab->input->selection_color(fl_rgb_color(80, 40, 80));
    tab->input->when(FL_WHEN_ENTER_KEY_ALWAYS);
    tab->input->callback(handleEnter, tab);

    tab->tabGroup->end();
    tab->tabGroup->resizable(tab->output);
    tabList.push_back(tab);

    return tab;
}

vector<string> splitPipe(string &cmd)
{
    vector<string> commands;
    stringstream ss(cmd);
    string s;
    while (getline(ss, s, '|'))
    {
        commands.push_back(s);
    }
    return commands;
}

void redirect(string &cmd)
{
    size_t outPos = cmd.find('>');
    if (outPos != string::npos)
    {
        string file = cmd.substr(outPos + 1);
        cmd = cmd.substr(0, outPos);
        istringstream f(file);
        string filename;
        f >> filename;
        int fd = open(filename.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }

    size_t pos = cmd.find('<');
    if (pos != string::npos)
    {
        string file = cmd.substr(pos + 1);
        cmd = cmd.substr(0, pos);
        istringstream f(file);
        string filename;
        f >> filename;
        int fd = open(filename.c_str(), O_RDONLY);
        dup2(fd, STDIN_FILENO);
        close(fd);
    }
}

void pipes(string &cmd)
{
    vector<string> cmds = splitPipe(cmd);
    int n = cmds.size();
    int pipes[n - 1][2];
    for (int i = 0; i < n - 1; i++)
        pipe(pipes[i]);
    for (int i = 0; i < n; i++)
    {
        pid_t pid = fork();
        if (pid == 0)
        {
            if (i > 0)
                dup2(pipes[i - 1][0], STDIN_FILENO);
            if (i < n - 1)
                dup2(pipes[i][1], STDOUT_FILENO);
            for (int j = 0; j < n - 1; j++)
            {
                close(pipes[j][0]);
                close(pipes[j][1]);
            }

            if (cmds[i].find('>') != string::npos || cmds[i].find('<') != string::npos)
                redirect(cmds[i]);

            istringstream iss(cmds[i]);
            string token;
            vector<char *> args;
            while (iss >> token)
                args.push_back(strdup(token.c_str()));
            args.push_back(nullptr);

            execvp(args[0], args.data());
            perror("execvp");
            exit(1);
        }
    }
    for (int i = 0; i < n - 1; i++)
    {
        close(pipes[i][0]);
        close(pipes[i][1]);
    }
    for (int i = 0; i < n; i++)
    {
        int status;
        wait(&status);
    }
    exit(0);
}

int main()
{
    setlocale(LC_ALL, "");
    prompt = getPrompt();
    
    const char *home = getenv("HOME");
    if (home)
    {
        historyFile = string(home) + "/.myterm_history";
    }
    else
    {
        historyFile = ".myterm_history";
    }
    
    Fl::set_font(FL_FREE_FONT, "/usr/share/fonts/truetype/noto/NotoSerifDevanagari-ExtraCondensedBlack.ttf");

    mainWindow = new Fl_Window(800, 600, "MyTerm - Custom Terminal");

    Fl_Button *addTabBtn = new Fl_Button(mainWindow->w()-80, 10, 30, 25, " + ");
    addTabBtn->labelsize(18);
    addTabBtn->callback(onNewTab);
    Fl_Button *closeTabBtn = new Fl_Button(mainWindow->w()-40, 10, 30, 25, "x");
    closeTabBtn->labelsize(18);
    closeTabBtn->callback(onCloseTab);

    addTabBtn->color(fl_rgb_color(64, 0, 48));
    addTabBtn->selection_color(fl_rgb_color(221, 72, 20));
    addTabBtn->labelcolor(FL_WHITE);
    addTabBtn->box(FL_FLAT_BOX);
    addTabBtn->labelfont(FL_BOLD);

    closeTabBtn->color(fl_rgb_color(64, 0, 48));
    closeTabBtn->selection_color(fl_rgb_color(150, 0, 0));
    closeTabBtn->labelcolor(FL_WHITE);
    closeTabBtn->box(FL_FLAT_BOX);
    closeTabBtn->labelfont(FL_BOLD);

    tabs = new Fl_Tabs(10, 20, 780, 560);
    tabs->begin();
    newTab("     Tab     ");
    tabs->end();
    tabs->callback(onTabChange);
    tabs->when(FL_WHEN_CHANGED);
    mainWindow->color(fl_rgb_color(48, 10, 36));
    mainWindow->box(FL_FLAT_BOX);
    tabs->color(fl_rgb_color(48, 10, 36));
    tabs->selection_color(fl_rgb_color(64, 0, 48));  // slightly lighter purple for tab highlight
    tabs->labelcolor(FL_WHITE);
    mainWindow->resizable(tabs);
    Fl_Box *borderTop = new Fl_Box(10, 45, 780, 1);
    borderTop->box(FL_FLAT_BOX);
    borderTop->color(FL_BLACK);
    mainWindow->end();
    mainWindow->show();

    Fl::add_handler(shortcuts);

    return Fl::run();
}

// g++ f.cpp -lfltk -o f