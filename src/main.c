/* SPDX-License-Identifier: GPL-2.0 */
/*
 * ObjHakr - Main
 *
 * Copyright (C) CookieOS Developers
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <objhakr.h>

void objhakr_print_version(void)
{
    printf("ObjHakr %s\n", OBJHAKR_VERSION);
}

void objhakr_print_help(void)
{
    printf("ObjHakr - Binary Resource Extraction and Rebuilding\n\n");

    printf("Usage:\n");
    printf("  objhakr inputfile(s) -o outputdir\n");
    printf("  objhakr --rebuild -i inputdir -o outputbinary\n\n");

    printf("Options:\n");
    printf("  -o PATH       Output directory or binary\n");
    printf("  -i PATH       Input directory for rebuilding\n");
    printf("  --rebuild     Rebuild a binary\n");
    printf("  --version     Display version\n");
    printf("  --help        Display help\n");
}

static int parse_args(int argc, char **argv,
                      struct objhakr_args *args)
{
    args->mode = OBJHAKR_EXTRACT;
    args->input_count = 0;
    args->input_dir = NULL;
    args->output = NULL;
    args->input_files = calloc(argc, sizeof(char *));

    if (!args->input_files)
        return -1;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--help")) {
            objhakr_print_help();
            free(args->input_files);
            exit(EXIT_SUCCESS);
        }

        if (!strcmp(argv[i], "--version")) {
            objhakr_print_version();
            free(args->input_files);
            exit(EXIT_SUCCESS);
        }

        if (!strcmp(argv[i], "--rebuild")) {
            args->mode = OBJHAKR_REBUILD;
            continue;
        }

        if (!strcmp(argv[i], "-o") ||
            !strcmp(argv[i], "-i")) {
            int is_output = !strcmp(argv[i], "-o");

            if (++i >= argc) {
                fprintf(stderr, "ObjHakr: Missing option argument\n");
                return -1;
            }

            if (is_output)
                args->output = argv[i];
            else
                args->input_dir = argv[i];

            continue;
        }

        if (argv[i][0] == '-') {
            fprintf(stderr, "ObjHakr: Unknown option: %s\n", argv[i]);
            return -1;
        }

        args->input_files[args->input_count++] = argv[i];
    }

    if (!args->output) {
        fprintf(stderr, "ObjHakr: Output path is required\n");
        return -1;
    }

    if (args->mode == OBJHAKR_EXTRACT && !args->input_count) {
        fprintf(stderr, "ObjHakr: No input files specified\n");
        return -1;
    }

    if (args->mode == OBJHAKR_REBUILD && !args->input_dir) {
        fprintf(stderr, "ObjHakr: Input directory is required\n");
        return -1;
    }

    if (args->mode == OBJHAKR_REBUILD && args->input_count) {
        fprintf(stderr, "ObjHakr: Unexpected input files in rebuild mode\n");
        return -1;
    }

    return 0;
}

int main(int argc, char **argv)
{
    struct objhakr_args args;
    int result = EXIT_SUCCESS;

    if (argc < 2) {
        objhakr_print_help();
        return EXIT_FAILURE;
    }

    if (parse_args(argc, argv, &args)) {
        free(args.input_files);
        return EXIT_FAILURE;
    }

    if (args.mode == OBJHAKR_EXTRACT) {
        for (int i = 0; i < args.input_count; i++) {
            printf("ObjHakr: Extracting %s\n", args.input_files[i]);

            if (objhakr_extract_file(args.input_files[i],
                                     args.output)) {
                fprintf(stderr, "ObjHakr: Extraction failed: %s\n",
                        args.input_files[i]);
                result = EXIT_FAILURE;
            }
        }
    } else {
        fprintf(stderr,
                "ObjHakr: Rebuilding is not implemented yet\n");
        result = EXIT_FAILURE;
    }

    free(args.input_files);
    return result;
}