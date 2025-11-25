#include "gui.h"
#include "utils.h"
#include "history.h"
#include <locale.h>
#include <cstdlib>
#include <FL/Fl.H>
#include <FL/fl_draw.H>
#include <FL/Fl_Box.H>

int main()
{
    setlocale(LC_ALL, "");
    prompt = getPrompt();
    
    const char *home = getenv("HOME");
    if (home)
    {
        historyFile = std::string(home) + "/.myterm_history";
    }
    else
    {
        historyFile = ".myterm_history";
    }
    
    Fl::set_font(FL_FREE_FONT, 
        "/usr/share/fonts/truetype/noto/NotoSerifDevanagari-ExtraCondensedBlack.ttf");

    mainWindow = new Fl_Window(800, 600, "MyTerm");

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
    tabs->selection_color(fl_rgb_color(64, 0, 48));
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