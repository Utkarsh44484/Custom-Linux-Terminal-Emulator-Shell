#include "myterm.h"
#include "parser.h"
#include "executor.h"
#include "multiwatch.h"
#include "gui.h"
#include "history.h"
#include "autocomplete.h"
#include <algorithm>

bool stopmultiwatch = false;
int searchflag = 0;
int autocompletewait = 0;
vector<string> allmatches;
int wordstart = 0;
int wordlen = 0;
string stringtosearch = "";
deque<string> history1000;
deque<string> historyfile;
vector<string> allfile_incurrdir;
char exepath[1024];

int NUM_TABS = 100;
vector<Tab> tabs(NUM_TABS);
int activetab = 0;
XFontSet fontset = nullptr;

// Signal handler
void handlesignal(int x)
{
    if (x == SIGINT)
    {
        stopmultiwatch = true; // For stopping multiwatch
    }
}

//   spawns the Tab Process
void createNewTabProcess(Display *display, Window window, GC gc, Tab &tab, int FONT_HEIGHT, int tabIndex, int totaltabs)
{
    int p2c[2], c2p[2]; // parent to child, child to parent
    pipe(p2c);
    pipe(c2p);

    pid_t pid = fork();
    if (pid == 0)
    {
        close(p2c[1]);
        close(c2p[0]);

        //  reading non-blocking
        fcntl(p2c[0], F_SETFL, O_NONBLOCK);

        char buffer[4096];
        while (true)
        {
            ssize_t bytes = read(p2c[0], buffer, sizeof(buffer) - 1);
            if (bytes > 0)
            {
                buffer[bytes] = '\0';
                string cmd(buffer);
                cmd.erase(cmd.find_last_not_of(" \n\r\t") + 1);

                if (cmd.rfind("CMD_STOP", 0) == 0)
                {
                    if (tab.currpid > 0)
                    {
                        kill(tab.currpid, SIGTSTP); // Stop the grandchild

                        // Add to background list
                        struct background bg;
                        bg.pid = tab.currpid;
                        bg.readend = tab.readfd;
                        bg.command = tab.running; // 'running' should be set by executecommand
                        bg.flag = -1;
                        tab.backgroundprocessinfo.push_back(bg);

                        // Report back to parent
                        write(c2p[1], "STOPPED\n", 8);

                        tab.currpid = 0;
                        tab.readfd = -1;
                    }
                }
                else
                {
                    // for normal command
                    tab.running = cmd; // for 'fg'
                    tab.currpid = 0;
                    // executecommand will either return output
                    // or set tab.currpid
                    string output = executecommand(cmd, display, window, gc, tab, FONT_HEIGHT, tabIndex, totaltabs);

                    if (!output.empty())
                    {
                        write(c2p[1], output.c_str(), output.size());
                    }

                    if (tab.currpid > 0)
                    {
                        string msg = "PID:" + to_string(tab.currpid) + "\n";
                        write(c2p[1], msg.c_str(), msg.size());
                    }
                }
            }

            if (tab.currpid > 0 && tab.readfd != -1)
            {
                while ((bytes = read(tab.readfd, buffer, sizeof(buffer) - 1)) > 0)
                {
                    buffer[bytes] = '\0';
                    // sending to parent
                    write(c2p[1], buffer, bytes);
                }

                int status;
                pid_t ended_pid = waitpid(tab.currpid, &status, WNOHANG);
                if (ended_pid == tab.currpid)
                {
                    // process terminated
                    while ((bytes = read(tab.readfd, buffer, sizeof(buffer) - 1)) > 0)
                    {
                        buffer[bytes] = '\0';
                        write(c2p[1], buffer, bytes);
                    }

                    write(c2p[1], "DONE\n", 5);
                    close(tab.readfd);
                    tab.currpid = 0;
                    tab.readfd = -1;
                }
            }

            usleep(10000); // Prevent 100% CPU
        }

        close(p2c[0]);
        close(c2p[1]);
        exit(0);
    }

    // Parent process
    close(p2c[0]);
    close(c2p[1]);

    // Make reading from child non-blocking
    fcntl(c2p[0], F_SETFL, O_NONBLOCK);

    // Store pipes and PID in parent tab struct
    tab.tabpid = pid;
    tab.fromchild = c2p[0];
    tab.tochild = p2c[1];

    tab.output_lines.push_back("New tab process started (PID: " + to_string(pid) + ")");
}
int main()
{
    signal(SIGINT, handlesignal);

    ssize_t len = readlink("/proc/self/exe", exepath, sizeof(exepath) - 1);
    if (len != -1)
    {
        exepath[len] = '\0';
    }
    else
    {
        cerr << "Warning: Could not read /proc/self/exe. New window (Ctrl+n) will not work." << endl;
        exepath[0] = '\0';
    }

    setlocale(LC_ALL, "");
    XSetLocaleModifiers("");

    loadhistory();
    loadallfiles();

    Display *display = XOpenDisplay(NULL);
    if (!display)
    {
        cerr << "Error: cannot open X display\n";
        return 1;
    }

    int screen = DefaultScreen(display);
    Window window = XCreateSimpleWindow(display, RootWindow(display, screen),
                                        100, 100, 800, 600, 2,
                                        WhitePixel(display, screen),
                                        BlackPixel(display, screen));
    GC gc = XCreateGC(display, window, 0, NULL);
    XSetForeground(display, gc, WhitePixel(display, screen));

    char **missing_list;
    int missing_count;
    char *def_string;
    fontset = XCreateFontSet(display, "-*-*-medium-r-*-*-20-*-*-*-*-*-*-*", &missing_list, &missing_count, &def_string);
    if (!fontset)
    {
        cerr << "Warning: could not create XFontSet, using fallback.\n";
    }
    XIM xim = XOpenIM(display, NULL, NULL, NULL);
    XIC xic = NULL;
    if (xim)
    {
        xic = XCreateIC(xim, XNInputStyle, XIMPreeditNothing | XIMStatusNothing, XNClientWindow, window, NULL);
        if (!xic)
        {
            cerr << "Warning: XCreateIC failed\n";
        }
    }
    else
    {
        cerr << "Warning: XOpenIM failed\n";
    }

    const int FONT_HEIGHT = 24;

    XSelectInput(display, window, ExposureMask | KeyPressMask);
    XMapWindow(display, window);
    XStoreName(display, window, "MyTerm");

    Atom wm_delete = XInternAtom(display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(display, window, &wm_delete, 1);

    bool cursor_visible = true;
    auto lastblink = chrono::steady_clock::now();
    string tempname = ".myterm_history";

    createNewTabProcess(display, window, gc, tabs[0], FONT_HEIGHT, 0, NUM_TABS);

    while (true)
    {
        bool needs_redraw = false;

        // check for messages from active tab Process
        if (tabs[activetab].tabpid > 0 && tabs[activetab].fromchild != -1)
        {
            char buf[4096];
            ssize_t bytesread;
            // read all available data
            while ((bytesread = read(tabs[activetab].fromchild, buf, sizeof(buf) - 1)) > 0)
            {
                buf[bytesread] = '\0';
                tabs[activetab].read_buffer += buf;
                needs_redraw = true;
            }

            // Process the buffer line by line
            size_t newline_pos;
            while ((newline_pos = tabs[activetab].read_buffer.find('\n')) != string::npos)
            {
                string line = tabs[activetab].read_buffer.substr(0, newline_pos);
                tabs[activetab].read_buffer.erase(0, newline_pos + 1);

                //  messages from tab process
                if (line.rfind("PID:", 0) == 0)
                {
                    tabs[activetab].currpid = stoi(line.substr(4));
                }
                else if (line == "DONE")
                {
                    tabs[activetab].currpid = 0;
                }
                else if (line == "STOPPED")
                {
                    tabs[activetab].currpid = 0;
                }
                else if (line == "CMD_CLEAR")
                {
                    tabs[activetab].output_lines.clear();
                }
                else
                {
                    // It's normal output
                    tabs[activetab].output_lines.push_back(line);
                }
            }
        }

        while (XPending(display) > 0)
        {
            XEvent event;
            XNextEvent(display, &event);

            if (event.type == KeyPress)
            {
                char text[256];
                KeySym keysym;
                Status status;
                int len = 0;

                if (xic)
                {
                    len = XmbLookupString(xic, &event.xkey, text, sizeof(text) - 1, &keysym, &status);
                }
                else
                {
                    len = XLookupString(&event.xkey, text, sizeof(text) - 1, &keysym, NULL);
                }
                if (len > 0)
                    text[len] = '\0';
                else
                    text[0] = '\0';

                bool ctrl = (event.xkey.state & ControlMask);
                bool shift = (event.xkey.state & ShiftMask);

                if (autocompletewait == 1)
                {
                    if (len > 0 && isdigit(text[0]))
                    {
                        int choice = atoi(text) - 1;
                        if (choice >= 0 && choice < (int)allmatches.size())
                        {
                            string completion = allmatches[choice];
                            tabs[activetab].input_buffer.replace(wordstart, wordlen, completion);
                            tabs[activetab].pos = wordstart + completion.length();
                        }
                    }
                    autocompletewait = 0;
                    allmatches.clear();
                }
                else if (ctrl && (keysym == XK_Tab || keysym == XK_Right))
                {
                    activetab = (activetab + 1) % NUM_TABS;
                    if (tabs[activetab].tabpid == -1) // If new tab, spawn its process
                    {
                        createNewTabProcess(display, window, gc, tabs[activetab], FONT_HEIGHT, activetab, NUM_TABS);
                    }
                }
                else if (ctrl && keysym == XK_Left)
                {
                    if (activetab != 0)
                    {
                        activetab = (activetab - 1 + NUM_TABS) % NUM_TABS;
                    }
                }
                else if (keysym == XK_Left)
                {
                    if (tabs[activetab].pos > 0)
                    {
                        tabs[activetab].pos--; // move cursor left
                    }
                }
                else if (keysym == XK_Right)
                {
                    if (tabs[activetab].pos < tabs[activetab].input_buffer.size())
                    {
                        tabs[activetab].pos++; // move cursor right
                    }
                }

                else if (ctrl && keysym == XK_a)
                {
                    tabs[activetab].pos = 0; // Home
                }
                else if (ctrl && keysym == XK_e)
                {
                    tabs[activetab].pos = tabs[activetab].input_buffer.size(); // End
                }
                else if (ctrl && keysym == XK_k)
                {
                    int tabtokill = activetab;

                    int opentabs = 0;
                    for (int i = 0; i < NUM_TABS; i++)
                    {
                        if (tabs[i].tabpid != -1)
                        {
                            opentabs++;
                        }
                    }

                    if (opentabs == 1 && tabtokill == 0)
                    {
                        // last tab,so exit
                        kill(tabs[0].tabpid, SIGKILL);
                        exit(0);
                    }
                    else if (tabtokill == 0)
                    {
                        // It is tab 0, but other tabs are open
                        tabs[0].output_lines.push_back("Error : Cannot kill main tab. Please close other tabs first");
                    }
                    else
                    {
                        kill(tabs[tabtokill].tabpid, SIGKILL);

                        waitpid(tabs[tabtokill].tabpid, NULL, 0);
                        close(tabs[tabtokill].tochild);
                        close(tabs[tabtokill].fromchild);

                        tabs[tabtokill] = Tab(); // Resets to default

                        activetab = tabtokill - 1;
                    }
                }
                else if (ctrl && keysym == XK_n)
                {
                    if (exepath[0] == '\0')
                    {
                        tabs[activetab].output_lines.push_back("Error: Executable path not found.");
                    }
                    else
                    {
                        pid_t pid = fork();
                        if (pid == 0)
                        {
                            char *new_argv[] = {exepath, NULL};
                            execvp(exepath, new_argv);
                            perror("execvp new window failed");
                            exit(1);
                        }
                        else if (pid < 0)
                        {
                            tabs[activetab].output_lines.push_back("Error: fork() failed.");
                        }
                    }
                }
                else if (ctrl && keysym == XK_c)
                {
                    tabs[activetab].tabhistory_index = -1;

                    if (tabs[activetab].currpid > 0)
                    {
                        kill(tabs[activetab].currpid, SIGINT);
                    }
                    else
                    {
                        tabs[activetab].input_buffer.clear(); // Clear input
                        tabs[activetab].pos = 0;
                    }
                }
                else if (ctrl && keysym == XK_z)
                {
                    if (tabs[activetab].currpid > 0)
                    {
                        //   Send STOP command to tab process
                        string stopcmd = "CMD_STOP\n";
                        write(tabs[activetab].tochild, stopcmd.c_str(), stopcmd.size());
                        tabs[activetab].currpid = 0;
                    }
                }

                else if (ctrl && keysym == XK_r)
                {
                    searchflag = searchflag ^ 1; // Toggle search flag
                }
                else if (keysym == XK_Tab)
                {
                    if (searchflag == 0)
                    {
                        pair<int, int> p = currword(tabs[activetab].input_buffer, tabs[activetab].pos);
                        wordstart = p.first;
                        wordlen = p.second;
                        string prefix = tabs[activetab].input_buffer.substr(wordstart, wordlen);
                        vector<string> matches;
                        for (const auto &file : allfile_incurrdir)
                        {
                            if (file.rfind(prefix, 0) == 0)
                            {
                                matches.push_back(file);
                            }
                        }
                        if (matches.empty())
                        {
                        }
                        else if (matches.size() == 1)
                        {
                            string completion = matches[0];
                            tabs[activetab].input_buffer.replace(wordstart, wordlen, completion);
                            tabs[activetab].pos = wordstart + completion.length();
                        }
                        else
                        {
                            string lcp = findprefix(matches);
                            if (lcp.length() > prefix.length())
                            {
                                tabs[activetab].input_buffer.replace(wordstart, wordlen, lcp);
                                tabs[activetab].pos = wordstart + lcp.length();
                            }
                            else
                            {
                                autocompletewait = 1;
                                allmatches = matches;
                            }
                        }
                    }
                }
                else if (keysym == XK_BackSpace)
                {
                    if (tabs[activetab].pos > 0)
                    {
                        tabs[activetab].input_buffer.erase(tabs[activetab].pos - 1, 1);
                        tabs[activetab].pos--;
                    }
                }
                else if (keysym == XK_Up)
                {
                    int n = tabs[activetab].tabhistory.size();
                    if (n > 0)
                    {
                        if (tabs[activetab].tabhistory_index == -1)
                        {
                            tabs[activetab].tabhistory_index = n - 1;
                        }
                        else if (tabs[activetab].tabhistory_index > 0)
                        {
                            // move one command back
                            tabs[activetab].tabhistory_index--;
                        }

                        string temp = tabs[activetab].tabhistory[tabs[activetab].tabhistory_index];
                        tabs[activetab].input_buffer = temp;
                        tabs[activetab].pos = temp.size();
                    }
                }
                else if (keysym == XK_Down)
                {
                    int n = tabs[activetab].tabhistory.size();
                    if (n > 0 && tabs[activetab].tabhistory_index != -1)
                    {
                        if (tabs[activetab].tabhistory_index < n - 1)
                        {
                            tabs[activetab].tabhistory_index++;
                            tabs[activetab].input_buffer = tabs[activetab].tabhistory[tabs[activetab].tabhistory_index];
                            tabs[activetab].pos = tabs[activetab].input_buffer.size();
                        }
                        else
                        {
                             
                            tabs[activetab].tabhistory_index = -1;
                            tabs[activetab].input_buffer.clear();
                            tabs[activetab].pos = 0;
                        }
                    }
                }

                else if (keysym == XK_Return)
                {
                    if (shift)
                    {
                        tabs[activetab].input_buffer.insert(tabs[activetab].pos, "\n");
                        tabs[activetab].pos++;
                    }
                    else if (searchflag == 1)
                    {
                        stringtosearch = tabs[activetab].input_buffer;
                        int x = findcommand(&tabs[activetab], stringtosearch);
                        if (x == 0)
                        {
                            findlcs(&tabs[activetab], stringtosearch);
                        }
                        tabs[activetab].input_buffer.clear();
                        tabs[activetab].pos = 0;
                        stringtosearch = "";
                        searchflag = 0;
                    }
                    else if (searchflag == 0)
                    {
                        // execute command ---
                        tabs[activetab].tabhistory_index = -1;
                        string prompt = "user@myterm> ";
                        string next_prompt = "> ";
                        string full_command = tabs[activetab].input_buffer;

                        // print command in tab
                        stringstream command_ss(full_command);
                        string line;
                        bool firstline = true;
                        while (getline(command_ss, line, '\n'))
                        {
                            tabs[activetab].output_lines.push_back((firstline ? prompt : next_prompt) + line);
                            firstline = false;
                        }
                        if (full_command.empty())
                        {
                            tabs[activetab].output_lines.push_back(prompt);
                        }

                        // Save to history
                        if (!full_command.empty() && full_command != "history")
                        {
                            int fd = open(tempname.c_str(), O_CREAT | O_WRONLY | O_APPEND, 0644);
                            if (fd > 0)
                            {
                                string temp1 = full_command + '\n';
                                write(fd, temp1.c_str(), temp1.size());
                                close(fd);
                            }
                            history1000.push_back(full_command);
                            if (history1000.size() > 1000)
                                history1000.pop_front();
                            historyfile.push_back(full_command);
                            if (historyfile.size() > 10000)
                                historyfile.pop_front();
                        }
                        tabs[activetab].tabhistory.push_back(full_command);

                        //  Send command to tab process
                        if (tabs[activetab].tabpid > 0)
                        {
                            string cmd = tabs[activetab].input_buffer + "\n";
                            write(tabs[activetab].tochild, cmd.c_str(), cmd.size());
                        }
                        else
                        {
                            tabs[activetab].output_lines.push_back("Error: No Running process for this tab.");
                        }
                        tabs[activetab].pos = 0;
                        tabs[activetab].input_buffer.clear();
                    }
                }
                else if (len > 0)
                {
                    tabs[activetab].tabhistory_index = -1;

                    tabs[activetab].input_buffer.insert(tabs[activetab].pos, text, len);
                    tabs[activetab].pos += len;
                    if (searchflag == 1)
                    {
                        stringtosearch = tabs[activetab].input_buffer;
                    }
                }

                needs_redraw = true;
                cursor_visible = true; // Reset cursor on keypress
                lastblink = chrono::steady_clock::now();
            }

            if (event.type == Expose)
            {
                needs_redraw = true;
            }

            if (event.type == ClientMessage && (Atom)event.xclient.data.l[0] == wm_delete)
            {
                int fd = open(".myterm_history", O_CREAT | O_WRONLY | O_TRUNC, 0644);
                if (fd < 0)
                {
                    perror("Failed to open history file for writing");
                }
                else
                {
                    for (auto i : historyfile)
                    {
                        string temp = i + '\n';
                        write(fd, temp.c_str(), temp.size());
                    }
                    close(fd);
                }
                if (xic)
                    XDestroyIC(xic);
                if (xim)
                    XCloseIM(xim);
                if (fontset)
                    XFreeFontSet(display, fontset);
                XFreeGC(display, gc);
                XCloseDisplay(display);

                // Kill all tab processes
                for (auto &tab : tabs)
                {
                    if (tab.tabpid > 0)
                    {
                        kill(tab.tabpid, SIGKILL);
                    }
                }
                return 0;
            }
        }

        //   Cursor blink
        auto now = chrono::steady_clock::now();
        if (chrono::duration_cast<chrono::milliseconds>(now - lastblink).count() > 500)
        {
            cursor_visible = !cursor_visible;
            lastblink = now;
            needs_redraw = true;
        }

        // Redraw if needed
        if (needs_redraw)
        {
            drawtab(display, window, gc, tabs[activetab], cursor_visible, FONT_HEIGHT, activetab, NUM_TABS);
        }

        usleep(10000);
    }
}