#include "history.h"
#include <fstream> // For ifstream

int lcs(string s1, string s2)
{
    int n1 = s1.size();
    int n2 = s2.size();
    vector<vector<int>> dp(n1 + 1, vector<int>(n2 + 1, 0));
    int ans = 0;
    for (int i = 1; i <= n1; i++)
    {
        for (int j = 1; j <= n2; j++)
        {
            if (s1[i - 1] == s2[j - 1])
            {
                dp[i][j] = dp[i - 1][j - 1] + 1;
                ans = max(ans, dp[i][j]);
            }
            else
            {
                dp[i][j] = 0; // Reset on mismatch
            }
        }
    }
    return ans;
}

void findlcs(Tab *tab, string temp)
{
    int mx = 0;
    string ans = "";
    for (int i = 0; i < (int)historyfile.size(); i++)
    {
        int length = lcs(temp, historyfile[i]);
        if (mx < length)
        {
            ans = historyfile[i];
            mx = length;
        }
    }
    if (mx > 2)
    {
        tab->output_lines.push_back("No exact match found, printing command with Longest substring");
        tab->output_lines.push_back("Command with Longest substring.........");
        tab->output_lines.push_back(ans);
    }
    else
    {
        tab->output_lines.push_back("Error: No match for search term in history");
    }
}

int findcommand(Tab *tab, string temp)
{
    int c = 0;
    for (int i = historyfile.size() - 1; i >= 0; i--)
    {
        c++;
        if (historyfile[i] == temp)
        {
            string msg = "Command Found in top " + to_string(c) + " most recent command";
            tab->output_lines.push_back(msg);
            return 1;
        }
    }
    return 0;
}

void loadhistory()
{
    string tempname = ".myterm_history";
    ifstream readfile(tempname);
    string line;
    while (getline(readfile, line))
    {
        if (line.size() != 0)
        {
            history1000.push_back(line);
            historyfile.push_back(line);
            if (history1000.size() > 1000)
            {
                history1000.pop_front();
            }
        }
    }
    readfile.close();
}