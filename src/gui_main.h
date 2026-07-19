#ifndef GUI_MAIN_H
#define GUI_MAIN_H

#include "platform.h"
#include "meta_keys.h"
#include "format.h"
#include "doc.h"

/*
Summary: GUI program entry point (no CRT); creates the main window with the header tree view and
         metadata editing panel, runs the message loop, then exits the process. An optional file
         path on the command line is validated and loaded at startup.
Inputs: None (arguments come from GetCommandLineW).
Outputs: None (exits with 0 on normal shutdown, 1 on startup failure).
*/
void entry_gui(void);

#endif
