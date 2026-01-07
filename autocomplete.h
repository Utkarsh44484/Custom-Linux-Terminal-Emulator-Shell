#pragma once
#include "myterm.h"

void loadallfiles();

string findprefix(vector<string> &matches);

pair<int, int> currword(string &buffer, int cursorPos);