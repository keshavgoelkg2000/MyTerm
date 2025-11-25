#ifndef AUTOCOMPLETE_H
#define AUTOCOMPLETE_H

#include <string>
#include <vector>

struct TabState;

std::vector<std::string> getMatchingFiles(const std::string &prefix);
std::string longestCommonPrefix(const std::vector<std::string> &files);
void handleAutocomplete(TabState *tab);

#endif