#ifndef GUI_H
#define GUI_H

#include <Fl/Fl.H>
#include <Fl/Fl_Input.H>
#include <FL/Fl_Window.H>
#include <FL/Fl_Tabs.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Multiline_Output.H>
#include <Fl/Fl_Button.H>
#include <FL/Fl_Scroll.H>

#include <string>
#include <vector>
#include <sys/types.h>

struct TabState;
struct MultiWatchData;

class MyOutput : public Fl_Multiline_Output {
public:
    using Fl_Multiline_Output::Fl_Multiline_Output;
    int handle(int event) override;
};

class MyInput : public Fl_Input {
public:
    using Fl_Input::Fl_Input;
    int handle(int event) override;
};

struct TabState {
    Fl_Group *tabGroup;
    MyOutput *output;
    MyInput *input;
    Fl_Button *closeBtn;

    pid_t childPid = -1;
    int pipefd = -1;
    std::string mlBuf;
    int tabIndex;
    bool continueML = false;
    std::vector<pid_t> multiWatchPids;
    std::vector<std::string> multiWatchFiles;
    bool multiWatchActive = false;
    bool searchMode = false;
    std::string searchPrompt;
    std::string outputBuffer;
    bool autocompleteMode = false;
    std::vector<std::string> autocompleteOptions;
    std::string autocompletePrefix;
};

struct MultiWatchData {
    std::vector<pid_t> childPids;
    std::vector<std::string> commands;
    std::vector<std::string> tempFiles;
    std::vector<int> fileFds;
    std::vector<off_t> fileOffsets;
    TabState *tab;
    bool running;
    int interval;
};

TabState *newTab(const char *label);
void onNewTab(Fl_Widget *w, void *data);
void onCloseTab(Fl_Widget *w, void *data);
void onTabChange(Fl_Widget *, void *);
void handleEnter(Fl_Widget *w, void *data);
int shortcuts(int event);

extern Fl_Tabs *tabs;
extern Fl_Button *newTabBtn;
extern Fl_Button *closeTabBtn;
extern std::vector<TabState *> tabList;
extern Fl_Window *mainWindow;
extern int currentTab;
extern std::string prompt;

#endif