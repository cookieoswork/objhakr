/* SPDX-License-Identifier: GPL-2.0 */
/*
 * ObjHakr - Binary Resource Extraction and Rebuilding
 *
 * Copyright (C) CookieOS Developers
 */

#ifndef OBJHAKR_H
#define OBJHAKR_H

#define OBJHAKR_VERSION "0.2.0"

#include <stddef.h>

enum objhakr_mode {
    OBJHAKR_EXTRACT,
    OBJHAKR_REBUILD
};

struct objhakr_args {
    enum objhakr_mode mode;
    char **input_files;
    int input_count;
    const char *input_dir;
    const char *output;
};

void objhakr_print_version(void);
void objhakr_print_help(void);

int objhakr_extract_file(const char *input, const char *output);
int objhakr_rebuild_file(const char *input_dir, const char *output);

int objhakr_extract_text(const char *input, const char *output_dir);

int objhakr_apply_text_edits(const char *input_dir,
                             unsigned char *binary,
                             size_t binary_size);

#endif