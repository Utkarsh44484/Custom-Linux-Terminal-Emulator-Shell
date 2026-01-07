#pragma once
#include "myterm.h"

// Longest common substring length
int lcs(string s1, string s2);

//  prints LCS match
void findlcs(Tab *tab, string temp);

int findcommand(Tab *tab, string temp);

void loadhistory();