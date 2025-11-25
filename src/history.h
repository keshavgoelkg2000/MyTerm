#ifndef HISTORY_H
#define HISTORY_H

#include <string>
#include <vector>

struct TabState;

void saveToHistory(const std::string &cmd);
std::vector<std::string> loadHistory();
void showHistory(TabState *tab);
std::string searchHistory(const std::string &searchTerm);
std::string longestCommonSubstring(const std::string &s1, const std::string &s2);

extern std::string historyFile;
extern const int MAX_HISTORY;

#endif