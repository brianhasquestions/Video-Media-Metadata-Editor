#ifndef MAIN_H
#define MAIN_H

#include "platform.h"
#include "meta_keys.h"
#include "format.h"

typedef struct
{
    const wchar_t * p_path;
    edit_request_t request;
    bool help_requested;
} app_args_t;

/*
Summary: Program entry point (no CRT); reads the command line, validates it, and dispatches
         viewing or editing for the requested file, then exits the process.
Inputs: None (arguments come from GetCommandLineW).
Outputs: None (exits with 0 on success, 1 on failure).
*/
void entry_main(void);

#endif
