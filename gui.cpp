#include "gui.h"

void drawtab(Display *display, Window window, GC gc, Tab &tab, bool cursorvisible, int fontheight, int activetabindex, int totaltabs)
{
    //  window attribute
    XWindowAttributes attrs;
    XGetWindowAttributes(display, window, &attrs);

    // background
    XSetForeground(display, gc, BlackPixel(display, DefaultScreen(display)));
    XFillRectangle(display, window, gc, 0, 0, attrs.width, attrs.height);

    // Foreground for text
    XSetForeground(display, gc, WhitePixel(display, DefaultScreen(display)));

    int x = 10;
    int y = fontheight + 10;

    // header
    string header = "Tab " + to_string(activetabindex + 1); // Fixed header
    XmbDrawString(display, window, fontset, gc, x, y, header.c_str(), header.length());
    y += fontheight + 10;

    // output area
    int maxlines = (attrs.height - y - fontheight * 3); // Reserve space for input
    int linesthatfit = maxlines / fontheight;
    int total_lines = tab.output_lines.size();
    int start = (total_lines > linesthatfit) ? total_lines - linesthatfit : 0;

    for (int i = start; i < total_lines; ++i)
    {
        XmbDrawString(display, window, fontset, gc, x, y,
                      tab.output_lines[i].c_str(), tab.output_lines[i].length());
        y += fontheight;
    }

    string prompt = (searchflag == 1) ? "Search> " : "user@myterm> ";
    string nextPrompt = "> "; // Prompt for subsequent lines
    string &full_buffer = tab.input_buffer;

    int cursor_xpos = x;
    int cursor_ypos = y;
    size_t linestart = 0;
    bool line1 = true; // first line

    do
    {
        size_t line_end = full_buffer.find('\n', linestart);
        if (line_end == string::npos)
        {
            line_end = full_buffer.length();
        }

        string currline = full_buffer.substr(linestart, line_end - linestart);
        string temppromt = line1 ? prompt : nextPrompt;
        string full_line = temppromt + currline;

        XmbDrawString(display, window, fontset, gc, x, y,
                      full_line.c_str(), full_line.length());

        if (tab.pos >= (int)linestart && tab.pos <= (int)line_end)
        {
            cursor_ypos = y;
            string before_cursor_on_line = temppromt + full_buffer.substr(linestart, tab.pos - linestart);
            cursor_xpos = x + XmbTextEscapement(fontset, before_cursor_on_line.c_str(), before_cursor_on_line.length());
        }

        y += fontheight;
        linestart = line_end + 1;
        line1 = false;

    } while (linestart <= full_buffer.length() && y < attrs.height);

    // Cursor
    if (cursorvisible)
    {
        int cursor_y_draw = cursor_ypos - fontheight + 4;
        XFillRectangle(display, window, gc, cursor_xpos, cursor_y_draw, 8, fontheight - 4);
    }

    // for autocomplete options
    if (autocompletewait == 1 && !allmatches.empty())
    {
        string options = "Choose: ";
        for (int i = 0; i < (int)allmatches.size(); ++i)
        {
            options += to_string(i + 1) + ". " + allmatches[i] + "  ";
        }
        XmbDrawString(display, window, fontset, gc, x, y, options.c_str(), options.length());
    }

    XSync(display, False);
}