#ifndef MAIN_H
#define MAIN_H

#include "platform.h"
#include "meta_keys.h"
#include "format.h"

typedef struct
{
    path_list_t paths;
    edit_request_t request;
    bool help_requested;
    bool keys_requested;
    bool json_output;
    bool summary_only;
    bool usage_error;
} app_args_t;

/*
Summary: Program entry point (no CRT); reads the command line, validates it, and dispatches
         viewing or editing for every requested file, then exits the process.
Inputs: None (arguments come from GetCommandLineW).
Outputs: None (exits with 0 on success, 1 when any file failed, 2 on a usage error).
*/
void entry_main(void);

#endif
