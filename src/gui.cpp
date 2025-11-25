#include "gui.h"
#include "utils.h"
#include "commands.h"
#include "history.h"
#include "autocomplete.h"
#include "multiwatch.h"
#include <FL/fl_ask.H>
#include <FL/Fl_Color_Chooser.H>
#include <FL/fl_draw.H>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <vector>
#include <string>
#include <cstring>


Fl_Tabs *tabs;
Fl_Button *newTabBtn;
Fl_Button *closeTabBtn;
std::vector<TabState *> tabList;
Fl_Window *mainWindow;
int currentTab = 0;
int globalHistoryPos = loadHistory().size()-1;
std::string prompt;

int MyInput::handle(int event)
{
    if (event == FL_KEYDOWN)
    {
        int key = Fl::event_key();
        unsigned state = Fl::event_state();
        
        if (key == FL_Tab)
        {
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
        if (user_data())
        {
            TabState *tab = static_cast<TabState *>(user_data());
            std::vector<std::string> history = loadHistory(); 

            if (key == FL_Up)
            {
                if (!history.empty() && globalHistoryPos > 0)
                {
                    globalHistoryPos--;
                    std::string cmd = prompt + history[globalHistoryPos];
                    tab->input->value(cmd.c_str());
                    tab->input->position(cmd.length());
                }
                return 1;
            }
            else if (key == FL_Down)
            {   
                if (!history.empty() && globalHistoryPos < (int)history.size() - 1)
                {
                    globalHistoryPos++;
                    std::string cmd = prompt + history[globalHistoryPos];
                    tab->input->value(cmd.c_str());
                    tab->input->position(cmd.length());
                }
                else
                {
                    globalHistoryPos = history.size();
                    tab->input->value(prompt.c_str()); 
                }
                return 1;
            }
        }
    }

    return Fl_Input::handle(event);
}


int MyOutput:: handle(int event) {
        if (event == FL_MOUSEWHEEL) {
            int dy = Fl::event_dy(); 
            int lines = 3;  
            
            int top, bottom;
            top = position();  
            if (dy > 0) {
                int newPos = (0 >= top - lines * 80) ? 0 : top - lines * 80;
                position(newPos);
            } else if (dy < 0) {
                int newPos = (size() <= top + lines * 80) ? size() : top + lines * 80;
                position(newPos);
            }
            
            return 1; 
        }
        return Fl_Multiline_Output::handle(event);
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
                    std::string old = tab->output->value();
                    old += "\n[multiWatch interrupted by user]\n";
                    tab->output->value(old.c_str());
                    tab->output->position(tab->output->size());

                    cleanupMultiWatch(tab);
                    tab->input->value(prompt.c_str());
                    tab->input->activate();
                    return 1;
                }

                pid_t pid = tab->childPid;
                if (pid > 0)
                {
                    kill(pid, SIGINT);
                    std::string old = tab->output->value();
                    old += "^C\n";
                    tab->output->value(old.c_str());
                    tab->output->position(tab->output->size());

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
                    std::string old = tab->output->value();
                    old += "\n[Cannot suspend multiWatch - use Ctrl+C to stop]\n";
                    tab->output->value(old.c_str());
                    tab->output->position(tab->output->size());

                    return 1;
                }
                
                pid_t pid = tab->childPid;
                if (pid > 0)
                {
                    kill(pid, SIGTSTP);
                    std::string old = tab->output->value();
                    old += "\n[Process suspended with SIGTSTP]\n";
                    tab->output->value(old.c_str());
                    tab->output->position(tab->output->size());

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
                std::string old = tab->output->value();
                old += "\n[Reverse history search - type search term and press Enter]\n";
                tab->output->value(old.c_str());
                tab->output->position(tab->output->size());

            }
            return 1;
        }
    }
    return 0;
}

void handleEnter(Fl_Widget *w, void *data)
{
    TabState *tab = static_cast<TabState *>(data);
    std::string cmd = tab->input->value();

    if (tab->autocompleteMode)
    {
        std::string selection = cmd.substr(prompt.length());
        
        try
        {
            int choice = stoi(selection);
            if (choice >= 1 && choice <= (int)tab->autocompleteOptions.size())
            {
                std::string selectedFile = tab->autocompleteOptions[choice - 1];
                std::string newInput = prompt + tab->autocompletePrefix + selectedFile;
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
        }
        
        tab->autocompleteMode = false;
        tab->autocompleteOptions.clear();
        tab->autocompletePrefix.clear();
    }

    if (tab->searchMode)
    {
        std::string searchTerm = cmd.substr(20);
        tab->searchMode = false;
        
        std::string old = tab->output->value();
        old += "(reverse-i-search): " + searchTerm + "\n";
        
        std::string result = searchHistory(searchTerm);
        old += result + "\n";
        
        tab->output->value(old.c_str());
        tab->output->position(tab->output->size());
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
        std::string old = tab->output->value();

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
        tab->output->position(tab->output->size());

        return;
    }

    cmd = tab->mlBuf + cmd;
    tab->mlBuf.clear();
    std::string old = tab->output->value();
    if (!tab->continueML)
        old += prompt + cmd + "\n";
    tab->continueML = false;
    tab->output->value(old.c_str());
    tab->output->position(tab->output->size());
    saveToHistory(cmd);
    globalHistoryPos = loadHistory().size();

    if (cmd == "history")
    {
        showHistory(tab);
        tab->input->value(prompt.c_str());
        return;
    }

    if (cmd.find("multiWatch") != std::string::npos)
    {
        int interval = 3;
        std::vector<std::string> commands = parseMultiWatch(cmd, interval);
        if (commands.empty())
        {
            old = tab->output->value();
            old += "Error: Invalid multiWatch syntax\n";
            old += "Usage: multiWatch [-n seconds] [\"cmd1\", \"cmd2\", \"cmd3\", ...]\n";
            old += "Example: multiWatch -n 5 [\"ls -l\", \"date\", \"echo hello\"]\n";
            tab->output->value(old.c_str());
            tab->output->position(tab->output->size());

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
        std::string dir = "";
        if (cmd.length() > 2)
            dir = cmd.substr(3);
        if (dir.empty())
            dir = getenv("HOME");
        
        if (dir[0] == '~')
        {
            const char *home = getenv("HOME");
            if (home)
                dir = std::string(home) + dir.substr(1);
        }
        
        int ret = chdir(dir.c_str());
        if (ret != 0)
        {
            old = tab->output->value();
            old += "cd: " + dir + ": No such file or directory\n";
            tab->output->value(old.c_str());
            tab->output->position(tab->output->size());

        }
        prompt = getPrompt();
        tab->input->value(prompt.c_str());
        return;
    }

    tab->input->deactivate();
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
    std::string label = "     Tab     ";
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

    tab->output = new MyOutput(20, 60, tab->tabGroup->w() - 20, tab->tabGroup->h()- 100);
    tab->output->box(FL_FLAT_BOX);
    tab->output->textfont(FL_COURIER);
    tab->output->color(fl_rgb_color(48, 10, 36));
    tab->output->selection_color(fl_rgb_color(80, 40, 80));
    tab->output->textcolor(FL_WHITE);
    tab->output->textsize(14);
    
    tab->input = new MyInput(20, mainWindow->h()-80, tab->tabGroup->w()-20, 30);
    tab->input->value(prompt.c_str());
    tab->input->cursor_color(FL_WHITE);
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