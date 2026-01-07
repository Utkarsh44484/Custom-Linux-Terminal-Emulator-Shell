#pragma once

#include <iostream>
#include <string>
#include <vector>
#include <deque>
#include <sstream>
#include <map>
#include <algorithm>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>
#include <X11/Xlocale.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <string.h>
#include <filesystem>
#include <iomanip>
#include <chrono>

using namespace std;

struct background
{
    pid_t pid;
    int flag;
    int readend;
    string command;
};

struct Tab
{
    string input_buffer;
    vector<string> output_lines;

    int tochild;       // write end (p -> c)
    int fromchild;     // read end (c -> p)
    pid_t tabpid = -1; // pid of tab process

    int pos;

    int currpid = 0;

    int readfd = -1;
    vector<background> backgroundprocessinfo;

    string running;
    vector<string> tabhistory;
    int tabhistory_index = -1;

    string read_buffer;
};

extern bool stopmultiwatch;
extern int searchflag;
extern int autocompletewait;
extern vector<string> allmatches;
extern int wordstart;
extern int wordlen;
extern string stringtosearch;
extern deque<string> history1000;
extern deque<string> historyfile;
extern vector<string> allfile_incurrdir;
extern char exepath[1024];
extern XFontSet fontset;

struct returnvarible;
vector<char *> parseargs(const string &commandstr);
struct returnvarible parseCommand(string commandline);
string executesimplecommand(const string &commandline, Tab &tab);
string executemultiplepipes(const vector<string> &commands, Tab &tab);
string executecommand(const string &commandline, Display *display, Window window, GC gc, Tab &tab, int h, int currtab, int totaltabs);
vector<string> parsemultiplecommand(string command, int *x);
void multiwatch(vector<string> commands, int tc);
void drawtab(Display *display, Window window, GC gc, Tab &tab, bool cursorvisible, int fontHeight, int activetabindex, int totaltabs);
int lcs(string s1, string s2);
void findlcs(Tab *tab, string temp);
int findcommand(Tab *tab, string temp);
void loadhistory();
void loadallfiles();
string findprefix(vector<string> &matches);
pair<int, int> currword(string &buffer, int cursorPos);
