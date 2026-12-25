/* SPDX-License-Identifier: GPL-2.0 */
/*
 * ObjHakr - Binary Resource Extraction and Rebuilding
 *
 * Copyright (C) CookieOS Developers
 */

#include <objhakr.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void objhakr_print_version(void)
{
    printf("ObjHakr %s\n", OBJHAKR_VERSION);
}

void objhakr_print_help(void)
{
    printf(
        "ObjHakr - Binary Resource Extraction and Rebuilding\n"
        "\n"
        "Usage:\n"
        "  objhakr [options] inputfile(s)\n"
        "  objhakr --rebuild -i inputdir -o outputbinary\n"
        "\n"
        "Options:\n"
        "  -o <directory>    Output directory for extraction\n"
        "  -i <directory>    Input directory for rebuilding\n"
        "  --rebuild         Rebuild a binary\n"
        "  --version         Display version information\n"
        "  --help            Display this help message\n"
    );
}

int main(int argc, char **argv)
{
    struct objhakr_args args = {
        .mode = OBJHAKR_EXTRACT,
        .input_files = NULL,
        .input_count = 0,
        .input_dir = NULL,
        .output = NULL
    };

    int result = EXIT_SUCCESS;

    args.input_files = calloc((size_t)argc, sizeof(char *));

    if (!args.input_files) {
        fprintf(stderr, "ObjHakr: Out of memory\n");
        return EXIT_FAILURE;
    }

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0) {
            objhakr_print_help();
            free(args.input_files);
            return EXIT_SUCCESS;
        }

        if (strcmp(argv[i], "--version") == 0) {
            objhakr_print_version();
            free(args.input_files);
            return EXIT_SUCCESS;
        }

        if (strcmp(argv[i], "--rebuild") == 0) {
            args.mode = OBJHAKR_REBUILD;
            continue;
        }

        if (strcmp(argv[i], "-o") == 0 ||
            strcmp(argv[i], "-i") == 0) {
            int is_output = strcmp(argv[i], "-o") == 0;

            if (i + 1 >= argc) {
                fprintf(stderr, "ObjHakr: %s requires an argument\n",
                        argv[i]);
                free(args.input_files);
                return EXIT_FAILURE;
            }

            if (is_output)
                args.output = argv[++i];
            else
                args.input_dir = argv[++i];

            continue;
        }

        if (argv[i][0] == '-') {
            fprintf(stderr, "ObjHakr: Unknown option: %s\n", argv[i]);
            free(args.input_files);
            return EXIT_FAILURE;
        }

        args.input_files[args.input_count++] = argv[i];
    }

    if (args.mode == OBJHAKR_REBUILD) {
        if (!args.input_dir || !args.output) {
            fprintf(stderr,
                    "ObjHakr: Rebuilding requires -i and -o\n");
            free(args.input_files);
            return EXIT_FAILURE;
        }

        printf("ObjHakr: Rebuilding from %s\n", args.input_dir);

        if (objhakr_rebuild_file(args.input_dir, args.output))
            result = EXIT_FAILURE;

        free(args.input_files);
        return result;
    }

    if (!args.output) {
        fprintf(stderr,
                "ObjHakr: Extraction requires an output directory (-o)\n");
        free(args.input_files);
        return EXIT_FAILURE;
    }

    if (args.input_count == 0) {
        fprintf(stderr, "ObjHakr: No input files specified\n");
        free(args.input_files);
        return EXIT_FAILURE;
    }

    for (int i = 0; i < args.input_count; i++) {
        printf("ObjHakr: Extracting %s\n", args.input_files[i]);

        if (objhakr_extract_file(args.input_files[i], args.output))
            result = EXIT_FAILURE;
    }

    free(args.input_files);
    return result;
}