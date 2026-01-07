#pragma once
#include "myterm.h"

vector<string> parsemultiplecommand(string command, int *x);
void multiwatch(vector<string> commands, int tc );

extern vector<pid_t> childpids;
extern vector<int> allfilefds;
extern vector<string> tempfiles;