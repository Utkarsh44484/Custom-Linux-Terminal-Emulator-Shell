#pragma once
#include "myterm.h"  

struct returnvarible
{
    vector<string> cmds;
    string ifile;
    string ofile;
};

vector<char *> parseargs(const string &commandstr);
struct returnvarible parseCommand(string commandline);