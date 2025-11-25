#ifndef COMMANDS_H
#define COMMANDS_H

#include <string>
#include <vector>

struct TabState;

void startCommand(TabState *tab, std::string &cmd);
void checkCommandOutput(void *data);
void pipes(std::string &cmd);
void redirect(std::string &cmd);
std::vector<std::string> splitPipe(std::string &cmd);

#endif