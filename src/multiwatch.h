#ifndef MULTIWATCH_H
#define MULTIWATCH_H

#include <string>
#include <vector>

struct TabState;
struct MultiWatchData;

std::vector<std::string> parseMultiWatch(const std::string &input, int &interval);
void executeMultiWatch(TabState *tab, const std::vector<std::string> &commands, int interval);
void multiWatchMonitor(void *data);
void cleanupMultiWatch(TabState *tab);

extern MultiWatchData *activeMultiWatch;

#endif