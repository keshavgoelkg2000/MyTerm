#include "commands.h"
#include "gui.h"
#include "utils.h"
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <errno.h>
#include <sstream>
#include <cstring>
#include <FL/Fl.H>

extern std::vector<TabState *> tabList;
extern std::string prompt;

void checkCommandOutput(void *data)
{
    TabState *tab = static_cast<TabState *>(data);
    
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

    char buffer[4096];
    ssize_t bytes = read(tab->pipefd, buffer, sizeof(buffer) - 1);
    
    if (bytes > 0)
    {
        buffer[bytes] = '\0';
        tab->outputBuffer += std::string(buffer);
        
        std::string old = tab->output->value();
        old += std::string(buffer);
        tab->output->value(old.c_str());
        tab->output->position(tab->output->size());

    }
    else if (bytes == 0)
    {
        close(tab->pipefd);
        tab->pipefd = -1;
        
        int status;
        waitpid(tab->childPid, &status, 0);
        tab->childPid = -1;
        
        tab->input->value(prompt.c_str());
        tab->input->activate();
        
        Fl::remove_timeout(checkCommandOutput, data);
        return;
    }
    else if (errno != EAGAIN && errno != EWOULDBLOCK)
    {
        close(tab->pipefd);
        tab->pipefd = -1;
        tab->childPid = -1;
        tab->input->activate();
        Fl::remove_timeout(checkCommandOutput, data);
        return;
    }
    
    int status;
    pid_t result = waitpid(tab->childPid, &status, WNOHANG);
    if (result != 0)
    {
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
    
    Fl::repeat_timeout(0.05, checkCommandOutput, data);
}

std::vector<std::string> splitPipe(std::string &cmd)
{
    std::vector<std::string> commands;
    std::stringstream ss(cmd);
    std::string s;
    while (getline(ss, s, '|'))
    {
        commands.push_back(s);
    }
    return commands;
}

void redirect(std::string &cmd)
{
    size_t outPos = cmd.find('>');
    if (outPos != std::string::npos)
    {
        std::string file = cmd.substr(outPos + 1);
        cmd = cmd.substr(0, outPos);
        std::istringstream f(file);
        std::string filename;
        f >> filename;
        int fd = open(filename.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        dup2(fd, STDOUT_FILENO);
        close(fd);
    }

    size_t pos = cmd.find('<');
    if (pos != std::string::npos)
    {
        std::string file = cmd.substr(pos + 1);
        cmd = cmd.substr(0, pos);
        std::istringstream f(file);
        std::string filename;
        f >> filename;
        int fd = open(filename.c_str(), O_RDONLY);
        dup2(fd, STDIN_FILENO);
        close(fd);
    }
}

void pipes(std::string &cmd)
{
    std::vector<std::string> cmds = splitPipe(cmd);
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

            if (cmds[i].find('>') != std::string::npos || cmds[i].find('<') != std::string::npos)
                redirect(cmds[i]);

            std::istringstream iss(cmds[i]);
            std::string token;
            std::vector<char *> args;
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

void startCommand(TabState *tab, std::string &cmd)
{
    int pipefd[2];
    if (pipe(pipefd) != 0)
    {
        std::string old = tab->output->value();
        old += "Error: Failed to create pipe\n";
        tab->output->value(old.c_str());
        tab->output->position(tab->output->size());

        return;
    }
    
    int flags = fcntl(pipefd[0], F_GETFL, 0);
    fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);

    pid_t pid = fork();
    if (pid == 0)
    {
        close(pipefd[0]);
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[1]);

        if (cmd.find('|') != std::string::npos)
        {
            pipes(cmd);
        }

        if (cmd.find('>') != std::string::npos || cmd.find('<') != std::string::npos)
        {
            redirect(cmd);
        }
        
        std::istringstream iss(cmd);
        std::string token;
        std::vector<char *> args;
        while (iss >> token)
            args.push_back(strdup(token.c_str()));
        args.push_back(nullptr);

        execvp(args[0], args.data());
        perror("execvp");
        exit(1);
    }
    else if (pid > 0)
    {
        close(pipefd[1]);
        tab->childPid = pid;
        tab->pipefd = pipefd[0];
        tab->outputBuffer.clear();
        
        Fl::add_timeout(0.05, checkCommandOutput, tab);
    }
    else
    {
        close(pipefd[0]);
        close(pipefd[1]);
        std::string old = tab->output->value();
        old += "Error: Failed to fork process\n";
        tab->output->value(old.c_str());
        tab->output->position(tab->output->size());

    }
}