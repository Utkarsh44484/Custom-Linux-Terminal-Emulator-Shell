#include "autocomplete.h"

void loadallfiles()
{
    string path = filesystem::current_path().string();
    allfile_incurrdir.clear();
    for (auto &i : filesystem::directory_iterator(path))
    {
        string filename = i.path().filename().string();
        if (i.is_directory())
        {
            allfile_incurrdir.push_back(filename + "/");  
        }
        else
        {
            allfile_incurrdir.push_back(filename);
        }
    }
}

string findprefix(vector<string> &allmatches)
{
    if (allmatches.empty())
        return "";

    string lcp = "";
    int n = allmatches.size();
    sort(allmatches.begin(), allmatches.end());
    for (int i = 0; i <allmatches[0].size(); i++)
    {
        if (allmatches[0][i] == allmatches[n - 1][i])
        {
            lcp += allmatches[0][i];
        }
        else
        {
            break;
        }
    }
    return lcp;
}

pair<int,int> currword( string &buffer, int cursorpos)
{
    int ws = cursorpos;
    int wl = 0; //length

    
    while (ws > 0)
    {
        if (isspace(buffer[ws - 1]))
        {
            break; // whitespace
        }
        ws--;
    }

    wl = cursorpos - ws;
    // pair<int,int>p;
    // return p;
    return {ws,wl};
}