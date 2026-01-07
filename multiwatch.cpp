#include "multiwatch.h"
#include "parser.h" // For parseCommand

vector<pid_t> childpids;
vector<int> allfilefds;
vector<string> tempfiles;

vector<string> parsemultiplecommand(string command, int *x)
{
    vector<string> ans;
    string c = "";
    int flag = 0; // 0 = outside quote, 1 = inside quote
    for (auto i : command)
    {
        if (i == '"')
        {
            if (flag == 0)
            {
                flag = 1; // Start of quoted command
            }
            else
            {
                flag = 0; // End of quoted command
                ans.push_back(c);
                c = "";
            }
        }
        else
        {
            if (flag == 1)
                c += i;
        }
    }
    *x = ans.size();
    return ans;
}

void multiwatch(vector<string> commands, int tc)
{
    childpids.clear();
    allfilefds.clear();
    tempfiles.clear();

    for (int i = 0; i < tc; i++)
    {
        pid_t childpid = fork();
        if (childpid < 0)
        {
            perror("fork failed");
            continue;
        }

        if (childpid == 0) // child process
        {
            pid_t my_pid = getpid();
            string fifoname = ".temp." + to_string(my_pid) + ".txt";

            mkfifo(fifoname.c_str(), 0600);

            int writefd = open(fifoname.c_str(), O_WRONLY);
            if (writefd < 0)
            {
                perror("open FIFO write failed");
                exit(1);
            }

            struct returnvarible rv = parseCommand(commands[i]);
            vector<string> args = rv.cmds;
            vector<char *> p;
            for (const auto &s : args)
            {
                p.push_back(const_cast<char *>(s.c_str()));
            }
            p.push_back(nullptr);

            while (1)
            {

                if (stopmultiwatch)
                {
                    break;
                }

                pid_t grandchild_pid = fork();
                if (grandchild_pid == 0) // Grandchild Process
                {
                    dup2(writefd, STDOUT_FILENO);
                    dup2(writefd, STDERR_FILENO);
                    close(writefd);

                    execvp(p[0], p.data());
                    perror("execvp failed");
                    exit(1);
                }
                waitpid(grandchild_pid, NULL, 0);

                if (stopmultiwatch)
                    break;
                sleep(2); // Wait 2 seconds
                if (stopmultiwatch)
                    break;
            }
            close(writefd);
            remove(fifoname.c_str()); // Clean up its own FIFO
            exit(0);
        }
        else // Main Process
        {
            childpids.push_back(childpid);
            string fifoname = ".temp." + to_string(childpid) + ".txt";
            tempfiles.push_back(fifoname);

            if (mkfifo(fifoname.c_str(), 0600) < 0 && errno != EEXIST)
            {
                perror("mkfifo in parent failed");
            }
        }
    }

    for (const string &filename : tempfiles)
    {
        int fd = -1;
        for (int i = 0; i < 5; ++i)
        {
            fd = open(filename.c_str(), O_RDONLY | O_NONBLOCK);
            if (fd >= 0)
                break;
            sleep(1);
        }

        if (fd < 0)
        {
            perror(("open FIFO read failed: " + filename).c_str());
        }
        else
        {
            allfilefds.push_back(fd);
        }
    }

    cout << "Starting multiwatch...... " << endl;

    stopmultiwatch = false; // Set global flag
    char buffer[4096];

    while (stopmultiwatch == false)
    {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        int max_fd = 0;

        for (int fd : allfilefds)
        {
            if (fd >= 0)
            {  
                FD_SET(fd, &read_fds);
                if (fd > max_fd)
                    max_fd = fd;
            }
        }

        if (max_fd == 0 && allfilefds.empty())
        {
            // All children failed to open
            break;
        }

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int ready = select(max_fd + 1, &read_fds, NULL, NULL, &timeout);

        if (ready < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }
            perror("select failed");
            break;
        }

        if (ready == 0)
            continue; // Timeout, no data

        // read data
        bool isoutput_ready = false;
        for (size_t i = 0; i < allfilefds.size(); ++i)
        {
            int fd = allfilefds[i];
            if (fd < 0 || !FD_ISSET(fd, &read_fds))
                continue;

            string curr_op;
            ssize_t n;
            while ((n = read(fd, buffer, sizeof(buffer) - 1)) > 0)
            {
                buffer[n] = '\0';
                curr_op += buffer;
            }

            if (!curr_op.empty())
            {
                isoutput_ready = true;
                auto t = time(nullptr);
                auto tm = *localtime(&t);
                stringstream ss;
                ss << put_time(&tm, "%Y-%m-%d %H:%M:%S");

                // Changed all tab.output_lines.push_back to cout
                cout << "\"" << commands[i] << "\", " << ss.str() << ":" << endl;
                cout << "----------------------------------------------------" << endl;

                stringstream content_ss(curr_op);
                string line;
                while (getline(content_ss, line))
                {
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();
                    cout << line << endl;
                }
                cout << "----------------------------------------------------" << endl;
            }
        }

        if (isoutput_ready)
        {
            
            fflush(stdout);
        }
    }

    //  Cleanup  
    stopmultiwatch = false; // Reset flag

     cout << "Multiwatch stopped..." << endl;
    fflush(stdout);

    for (int fd : allfilefds)
    {
        if (fd >= 0)
            close(fd);
    }
    for (pid_t pid : childpids)
    {
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
    }
    for (const string &filename : tempfiles)
    {
        remove(filename.c_str()); // Delete the FIFO file
    }

    tempfiles.clear();
    childpids.clear();
    allfilefds.clear();
}
