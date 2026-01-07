#include "executor.h"
#include "parser.h"
#include "multiwatch.h"
#include "history.h" // For history1000
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <algorithm>
#include <glob.h> //for *.txt expansion, specially for commands like ls *.txt

vector<string> expandwildcards(const vector<string> &cmdargs)
{
    if (cmdargs.empty())
    {
        return {};
    }
    vector<string> expanded_args;
    glob_t glob_output;

    // add the command
    expanded_args.push_back(cmdargs[0]);

    // loop through all arguments
    for (size_t i = 1; i < cmdargs.size(); ++i)
    {
        const string &arg = cmdargs[i];

        // check for wildcard
        if (arg.find('*') != string::npos || arg.find('?') != string::npos)
        {

            int flag = glob(arg.c_str(), GLOB_TILDE | GLOB_NOCHECK, NULL, &glob_output);
            if (flag == 0)
            {
                // add all matches from glob
                for (size_t j = 0; j < glob_output.gl_pathc; ++j)
                {
                    expanded_args.push_back(string(glob_output.gl_pathv[j]));
                }
                globfree(&glob_output);
            }
            else
            {
                // glob failed
                expanded_args.push_back(arg);
            }
        }
        else
        {
            // Not a wildcard, just add it
            expanded_args.push_back(arg);
        }
    }
    return expanded_args;
}

string executemultiplepipes(const vector<string> &commands, Tab &tab)
{
    int num_commands = commands.size();
    if (num_commands == 0)
        return "";

    int mainpipe[2];
    if (pipe(mainpipe) < 0)
        return "Error: pipe() failed for capturing output.";

    vector<pid_t> pids;
    pid_t lpid = 0;
    int inputfd = STDIN_FILENO;

    for (int i = 0; i < num_commands; ++i)
    {
        int pipefd[2];
        if (i < num_commands - 1)
        {
            if (pipe(pipefd) < 0)
                return "Error: pipe() failed.";
        }

        pid_t pid = fork();
        if (pid < 0)
            return "Error: fork() failed.";

        if (pid == 0)
        {
            // child process
            if (inputfd != STDIN_FILENO)
            {
                dup2(inputfd, STDIN_FILENO);
                close(inputfd);
            }

            if (i < num_commands - 1)
            {
                // Not the last command: output to pipe
                close(pipefd[0]);
                dup2(pipefd[1], STDOUT_FILENO);
                close(pipefd[1]);
            }
            else
            {
                // Last command output to mainpipe
                close(mainpipe[0]);
                dup2(mainpipe[1], STDOUT_FILENO);
                close(mainpipe[1]);
            }

            dup2(STDOUT_FILENO, STDERR_FILENO);

            stringstream ss_cmd(commands[i]);
            string arg_str;
            vector<string> arg_list;
            while (ss_cmd >> arg_str)
            {
                arg_list.push_back(arg_str);
            }

            if (arg_list.empty())
            {
                exit(0); // Nothing to do
            }

            vector<string> expanded_args = expandwildcards(arg_list);

            vector<char *> args;
            for (const auto &s : expanded_args)
            {
                args.push_back(const_cast<char *>(s.c_str()));
            }
            args.push_back(nullptr);

            execvp(args[0], args.data());
            perror(("execvp for '" + commands[i] + "' failed").c_str());
            exit(EXIT_FAILURE);
        }
        else
        {
            // Parent process
            lpid = pid;
            pids.push_back(pid);

            if (inputfd != STDIN_FILENO)
            {
                close(inputfd);
            }
            if (i < num_commands - 1)
            {
                close(pipefd[1]);
                inputfd = pipefd[0];
            }
        }
    }

    close(mainpipe[1]);                      // close the final write end
    fcntl(mainpipe[0], F_SETFL, O_NONBLOCK); // makeing final read non-blocking

    tab.currpid = lpid;
    tab.readfd = mainpipe[0];

    if (num_commands > 1)
    {
        close(inputfd);
    }
    return "";
}

string executesimplecommand(const string &commandline, Tab &tab)
{
    struct returnvarible rv;
    rv = parseCommand(commandline);

    vector<string> cmdstring;
    string ifile, outfile;

    cmdstring = rv.cmds;
    ifile = rv.ifile;
    outfile = rv.ofile;
    if (cmdstring.empty())
        return "";

    int pipefd[2];
    if (pipe(pipefd) < 0)
        return "pipe() failed";

    pid_t pid = fork();
    if (pid < 0)
        return "fork() failed";

    if (pid == 0)
    {
        close(pipefd[0]); // Close read end

        if (ifile.empty() == false)
        {
            int in_fd = open(ifile.c_str(), O_RDONLY);
            if (in_fd < 0)
            {
                perror("open input file failed");
                exit(EXIT_FAILURE);
            }
            dup2(in_fd, STDIN_FILENO);
            close(in_fd);
        }

        if (outfile.empty() == false)
        {
            int out_fd = open(outfile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
            if (out_fd < 0)
            {
                perror("open output file failed");
                exit(EXIT_FAILURE);
            }
            dup2(out_fd, STDOUT_FILENO);
            close(out_fd);
        }
        else
        {
            dup2(pipefd[1], STDOUT_FILENO);
        }

        dup2(STDOUT_FILENO, STDERR_FILENO);
        close(pipefd[1]);

        vector<string> expanded_args = expandwildcards(cmdstring);

        vector<char *> args_c;
        for (const auto &s : expanded_args)
        {
            args_c.push_back(const_cast<char *>(s.c_str()));
        }
        args_c.push_back(nullptr);
 
        execvp(args_c[0], args_c.data());
        perror("execvp failed");
        exit(1);
    }
    else
    {
        fcntl(pipefd[0], F_SETFL, O_NONBLOCK); // Make read end non-blocking

        // Store PID and FD
        tab.currpid = pid;
        tab.readfd = pipefd[0];

        close(pipefd[1]); // close write end
        return "";
    }
}

string executecommand(const string &commandline, Display *display, Window window, GC gc, Tab &tab, int h, int currtab, int totaltabs)
{
    if (commandline.empty())
    {
        return "";
    }

    vector<string> args;
    struct returnvarible rv;

    string temp_in, temp_out;
    rv = parseCommand(commandline);

    args = rv.cmds;
    temp_in = rv.ifile;
    temp_out = rv.ofile;
    if (args.empty())
        return "";

    if (args[0] == "cd")
    {
        string path = (args.size() > 1) ? args[1] : "";
        if (path.empty() || path == "~")
        {
            const char *currdir = getenv("HOME");
            if (currdir == NULL)
                return "Error: HOME environment variable not set.";
            path = currdir;
        }
        if (chdir(path.c_str()) != 0)
        {
            return "cd: " + string(strerror(errno));
        }

        loadallfiles();

        return "";
    }

    if (args[0] == "multiWatch")
    {
        stringstream tempss(commandline);
        string firstword;
        tempss >> firstword;
        string commandset;
        getline(tempss, commandset);
        commandset.erase(0, commandset.find_first_not_of(" \t"));

        int totalcmd = 0;
        vector<string> multiplecommands = parsemultiplecommand(commandset, &totalcmd);

        //   new process to run the multiwatch loop
        int pipefd[2];
        if (pipe(pipefd) < 0)
            return "pipe() failed";

        pid_t watch_pid = fork();
        if (watch_pid < 0)
            return "fork() failed";

        if (watch_pid == 0)
        {
            close(pipefd[0]);
            dup2(pipefd[1], STDOUT_FILENO);
            dup2(pipefd[1], STDERR_FILENO);
            close(pipefd[1]);

            multiwatch(multiplecommands, totalcmd);
            exit(0);
        }
        else
        {
            // parent
            close(pipefd[1]);

            // set this as current fg process
            tab.currpid = watch_pid;
            tab.readfd = pipefd[0];
            fcntl(tab.readfd, F_SETFL, O_NONBLOCK); // Make read non-blocking

            return ""; // not waiting for child
        }
    }

    if (args[0] == "clear")
    {
        return "CMD_CLEAR\n";
    }

    if (args[0] == "history")
    {
        string history_output;
        for (auto i : history1000)
        {
            history_output += i + "\n";
        }
        return history_output;
    }

    if (args[0] == "jobs")
    {
        string output_str;
        if (tab.backgroundprocessinfo.empty())
        {
            return "";
        }

        // Loop through bg process list and build an output string
        for (const auto &bg : tab.backgroundprocessinfo)
        {
            string currstate;
            if (bg.flag == -1)
            {
                currstate = "Paused";
            }
            else
            {
                currstate = "Running";
            }
            output_str += to_string(bg.pid) + "  " + currstate + "    " + bg.command + "\n";
        }
        return output_str;
    }
    if (args[0] == "fg")
    {

        pid_t pid = stoi(args[1]);
        int flag = 0;
        int readend1;
        string temp;
        // searching background list
        for (auto i : tab.backgroundprocessinfo)
        {
            if (i.pid == pid)
            {
                flag = 1;
                readend1 = i.readend;
                temp = i.command;
                break;
            }
        }
        if (flag == 0)
        {
            return "Invalid Process id";
        }

        // move from background to foreground
        tab.currpid = pid;
        tab.readfd = readend1;
        tab.running = temp;
        kill(pid, SIGCONT);

        // remove from background list
        tab.backgroundprocessinfo.erase(
            remove_if(tab.backgroundprocessinfo.begin(),
                      tab.backgroundprocessinfo.end(),
                      [pid](const background &bg)
                      { return bg.pid == pid; }),
            tab.backgroundprocessinfo.end());

        return "";
    }

    vector<string> commands;
    stringstream ss(commandline);
    string command;
    while (getline(ss, command, '|'))
    {
        size_t first = command.find_first_not_of(" \t");
        if (string::npos != first)
        {
            size_t last = command.find_last_not_of(" \t");
            commands.push_back(command.substr(first, (last - first + 1)));
        }
    }

    if (commands.size() == 1)
    {
        // no pipes
        return executesimplecommand(commands[0], tab);
    }
    else if (commands.size() > 1)
    {
        // piped command
        return executemultiplepipes(commands, tab);
    }
    else
    {
        return "";
    }
}
