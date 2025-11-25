#include "autocomplete.h"
#include "gui.h"
#include <dirent.h>
#include <algorithm>

extern std::string prompt;

std::vector<std::string> getMatchingFiles(const std::string &prefix)
{
    std::vector<std::string> matches;
    DIR *dir = opendir(".");
    
    if (!dir)
        return matches;
    
    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr)
    {
        std::string filename = entry->d_name;
        
        if (filename == "." || filename == "..")
            continue;
        
        if (prefix.empty() || filename.substr(0, prefix.length()) == prefix)
        {
            matches.push_back(filename);
        }
    }
    
    closedir(dir);
    std::sort(matches.begin(), matches.end());
    return matches;
}

std::string longestCommonPrefix(const std::vector<std::string> &files)
{
    if (files.empty())
        return "";
    
    if (files.size() == 1)
        return files[0];
    
    std::string prefix = files[0];
    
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
    std::string inputValue = tab->input->value();
    std::string cmd;
    
    if (inputValue.length() > prompt.length())
    {
        cmd = inputValue.substr(prompt.length());
    }
    else
    {
        return;
    }
    
    size_t lastSpace = cmd.rfind(' ');
    std::string beforeLastWord = "";
    std::string lastWord = cmd;
    
    if (lastSpace != std::string::npos)
    {
        beforeLastWord = cmd.substr(0, lastSpace + 1);
        lastWord = cmd.substr(lastSpace + 1);
    }
    
    std::vector<std::string> matches = getMatchingFiles(lastWord);
    
    if (matches.empty())
    {
        return;
    }
    else if (matches.size() == 1)
    {
        std::string newInput = prompt + beforeLastWord + matches[0];
        tab->input->value(newInput.c_str());
        tab->input->position(newInput.length());
    }
    else
    {
        std::string commonPrefix = longestCommonPrefix(matches);
        
        if (commonPrefix.length() > lastWord.length())
        {
            std::string newInput = prompt + beforeLastWord + commonPrefix;
            tab->input->value(newInput.c_str());
            tab->input->position(newInput.length());
        }
        
        std::string old = tab->output->value();
        old += "\nMatching files:\n";
        for (size_t i = 0; i < matches.size(); i++)
        {
            old += "  " + std::to_string(i + 1) + ". " + matches[i] + "\n";
        }
        old += "Enter number to select (or continue typing): ";
        tab->output->value(old.c_str());
        tab->output->position(tab->output->size());

        
        tab->autocompleteMode = true;
        tab->autocompleteOptions = matches;
        tab->autocompletePrefix = beforeLastWord;
    }
}