#include "parser.h"

vector<char *> parseargs(const string &commandstr)
{
    vector<char *> args;
    vector<string> cmdarray;
    cmdarray.clear();
    string currarg;
    char inquote = 0;

    for (auto c : commandstr)
    {
        if (inquote != 0)
        {
            if (c == inquote)
            {
                inquote = 0;
            }
            else
            {
                currarg += c;
            }
        }
        else
        {
            if (c == '\'' || c == '"')
            {
                inquote = c;
            }
            else if (isspace(c))
            {
                if (!currarg.empty())
                {
                    cmdarray.push_back(currarg);
                    currarg.clear();
                }
            }
            else
            {
                currarg += c;
            }
        }
    }
    if (!currarg.empty())
    {
        cmdarray.push_back(currarg);
    }

    for (const auto &s : cmdarray)
    {
        args.push_back(const_cast<char *>(s.c_str()));
    }
    args.push_back(nullptr);
    return args;
}

struct returnvarible parseCommand(string commandline)
{
    struct returnvarible rv;
    vector<string> temp_cmds;
    string temp_ifile;
    string temp_ofile;

    vector<string> cmdarray;
    string currarg;
    char inquote = 0;

    for (char c : commandline)
    {
        if (inquote != 0)
        {
            if (c == inquote)
            {
                inquote = 0;
            }
            else
            {
                currarg += c;
            }
        }
        else
        {
            if (c == '\'' || c == '"')
            {
                inquote = c;
            }
            else if (isspace(c))
            {
                if (!currarg.empty())
                {
                    cmdarray.push_back(currarg);
                    currarg.clear();
                }
            }
            else
            {
                currarg += c;
            }
        }
    }
    if (!currarg.empty())
    {
        cmdarray.push_back(currarg);
    }

    int nextisinp = 0;
    int nextisout = 0;
    for (auto &i : cmdarray)
    {
        if (i == "<")
        {
            nextisinp = 1;
        }
        else if (i == ">")
        {
            nextisout = 1;
        }
        else if (nextisinp)
        {
            temp_ifile = i;
            nextisinp = 0;
        }
        else if (nextisout)
        {
            temp_ofile = i;
            nextisout = 0;
        }
        else
        {
            temp_cmds.push_back(i);
        }
    }
    rv.cmds = temp_cmds;
    rv.ifile = temp_ifile;
    rv.ofile = temp_ofile;
    return rv;
}