#pragma once
#include "myterm.h"

string executesimplecommand(const string &commandline, Tab &tab);
string executemultiplepipes(const vector<string> &commands, Tab &tab);
string executecommand(const string &commandline, Display *display, Window window, GC gc, Tab &tab, int h, int currtab, int totaltabs);
void wakeupproess(pid_t);