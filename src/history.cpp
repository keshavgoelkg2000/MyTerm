#include "history.h"
#include "gui.h"
#include <fstream>
#include <algorithm>
#include <sstream>

std::string historyFile;
const int MAX_HISTORY = 10000;

void saveToHistory(const std::string &cmd)
{
    if (cmd.empty() || cmd == "history")
        return;

    std::vector<std::string> history = loadHistory();
    history.push_back(cmd);
    
    if (history.size() > MAX_HISTORY)
    {
        history.erase(history.begin(), history.begin() + (history.size() - MAX_HISTORY));
    }
    
    std::ofstream file(historyFile, std::ios::trunc);
    if (file.is_open())
    {
        for (const std::string &line : history)
        {
            file << line << "\n";
        }
        file.close();
    }
}

std::vector<std::string> loadHistory()
{
    std::vector<std::string> history;
    std::ifstream file(historyFile);
    if (file.is_open())
    {
        std::string line;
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
    std::vector<std::string> history = loadHistory();
    std::string output;
    
    int start = std::max(0, (int)history.size() - 1000);
    int lineNum = start + 1;
    
    for (int i = start; i < (int)history.size(); i++)
    {
        output += std::to_string(lineNum) + "  " + history[i] + "\n";
        lineNum++;
    }
    
    if (output.empty())
        output = "No history available\n";
    
    std::string old = tab->output->value();
    old += output;
    tab->output->value(old.c_str());
    tab->output->position(tab->output->size());

}

std::string longestCommonSubstring(const std::string &s1, const std::string &s2)
{
    int m = s1.length();
    int n = s2.length();
    int maxLen = 0;
    int endIndex = 0;
    
    std::vector<std::vector<int>> dp(m + 1, std::vector<int>(n + 1, 0));
    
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

std::string searchHistory(const std::string &searchTerm)
{
    std::vector<std::string> history = loadHistory();
    std::string result;
    
    for (int i = history.size() - 1; i >= 0; i--)
    {
        if (history[i] == searchTerm)
        {
            return history[i];
        }
    }
    
    struct MatchInfo {
        std::string command;
        int matchLen;
        int historyIndex;
    };
    
    std::vector<MatchInfo> allMatches;
    int maxMatchLen = 0;
    
    for (int i = history.size() - 1; i >= 0; i--)
    {
        std::string lcs = longestCommonSubstring(searchTerm, history[i]);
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
    
    std::vector<std::string> bestMatches;
    for (const auto &match : allMatches)
    {
        if (match.matchLen == maxMatchLen)
        {
            bool isDuplicate = false;
            for (const std::string &existing : bestMatches)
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
        result = "Multiple commands found with longest substring match (length: " + std::to_string(maxMatchLen) + "):\n";
        for (size_t i = 0; i < bestMatches.size(); i++)
        {
            result += "  " + std::to_string(i + 1) + ". " + bestMatches[i] + "\n";
        }
        return result;
    }
}