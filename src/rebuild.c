/* SPDX-License-Identifier: GPL-2.0 */
/*
 * ObjHakr - Binary Resource Extraction and Rebuilding
 *
 * Copyright (C) CookieOS Developers
 */

#include <objhakr.h>

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

static int parse_number(const char *str, uint64_t *value)
{
    char *end;
    unsigned long long parsed;

    if (!str || !*str || *str == '-')
        return -1;

    errno = 0;
    parsed = strtoull(str, &end, 10);

    if (errno || *end != '\0')
        return -1;

    *value = (uint64_t)parsed;
    return 0;
}

static int valid_section_filename(const char *filename)
{
    const char *p;

    if (!filename || strncmp(filename, "sec-", 4) != 0)
        return 0;

    p = filename + 4;

    if (*p < '0' || *p > '9')
        return 0;

    while (*p >= '0' && *p <= '9')
        p++;

    return strcmp(p, ".bin") == 0;
}

static int read_exact_file(const char *path, unsigned char *buffer,
                           size_t expected_size)
{
    FILE *file;
    size_t bytes_read;
    int extra;

    file = fopen(path, "rb");

    if (!file) {
        fprintf(stderr, "ObjHakr: Cannot open %s: %s\n",
                path, strerror(errno));
        return -1;
    }

    bytes_read = fread(buffer, 1, expected_size, file);

    if (bytes_read != expected_size) {
        fprintf(stderr, "ObjHakr: Invalid file size: %s\n", path);
        fclose(file);
        return -1;
    }

    extra = fgetc(file);

    if (extra != EOF) {
        fprintf(stderr, "ObjHakr: File is larger than expected: %s\n",
                path);
        fclose(file);
        return -1;
    }

    if (ferror(file)) {
        fprintf(stderr, "ObjHakr: Error reading %s\n", path);
        fclose(file);
        return -1;
    }

    fclose(file);
    return 0;
}

static int write_binary(const char *path, const unsigned char *data,
                        size_t size)
{
    FILE *file;
    size_t bytes_written;

    file = fopen(path, "wb");

    if (!file) {
        fprintf(stderr, "ObjHakr: Cannot create %s: %s\n",
                path, strerror(errno));
        return -1;
    }

    bytes_written = fwrite(data, 1, size, file);

    if (bytes_written != size) {
        fprintf(stderr, "ObjHakr: Error writing %s\n", path);
        fclose(file);
        return -1;
    }

    if (fclose(file) != 0) {
        fprintf(stderr, "ObjHakr: Error closing %s\n", path);
        return -1;
    }

    return 0;
}

int objhakr_rebuild_file(const char *input_dir, const char *output)
{
    char original_path[4096];
    char manifest_path[4096];
    char section_path[4096];
    char line[8192];

    unsigned char *binary = NULL;
    size_t binary_size = 0;

    FILE *manifest = NULL;
    FILE *original = NULL;

    int result = -1;

    if (!input_dir || !output) {
        fprintf(stderr, "ObjHakr: Invalid rebuild arguments\n");
        return -1;
    }

    if (snprintf(original_path, sizeof(original_path),
                 "%s/original.bin", input_dir) >=
        (int)sizeof(original_path)) {
        fprintf(stderr, "ObjHakr: Input path is too long\n");
        return -1;
    }

    if (snprintf(manifest_path, sizeof(manifest_path),
                 "%s/manifest.txt", input_dir) >=
        (int)sizeof(manifest_path)) {
        fprintf(stderr, "ObjHakr: Manifest path is too long\n");
        return -1;
    }

    original = fopen(original_path, "rb");

    if (!original) {
        fprintf(stderr, "ObjHakr: Cannot open original binary: %s\n",
                strerror(errno));
        goto cleanup;
    }

    if (fseek(original, 0, SEEK_END) != 0)
        goto cleanup;

    {
        long length = ftell(original);

        if (length < 0) {
            fprintf(stderr, "ObjHakr: Cannot determine binary size\n");
            goto cleanup;
        }

        binary_size = (size_t)length;
    }

    if (fseek(original, 0, SEEK_SET) != 0)
        goto cleanup;

    binary = malloc(binary_size ? binary_size : 1);

    if (!binary) {
        fprintf(stderr, "ObjHakr: Out of memory\n");
        goto cleanup;
    }

    if (fread(binary, 1, binary_size, original) != binary_size) {
        fprintf(stderr, "ObjHakr: Cannot read original binary\n");
        goto cleanup;
    }

    fclose(original);
    original = NULL;

    manifest = fopen(manifest_path, "r");

    if (!manifest) {
        fprintf(stderr, "ObjHakr: Cannot open manifest: %s\n",
                strerror(errno));
        goto cleanup;
    }

    while (fgets(line, sizeof(line), manifest)) {
        char *fields[6];
        char *cursor;
        char *field;
        uint64_t offset;
        uint64_t size;

        if (line[0] == '\n' || line[0] == '#' || line[0] == '\0')
            continue;

        if (!strchr(line, '\t'))
            continue;

        line[strcspn(line, "\r\n")] = '\0';
        cursor = line;

        for (int i = 0; i < 6; i++) {
            fields[i] = cursor;
            field = strchr(cursor, '\t');

            if (i < 5) {
                if (!field) {
                    fprintf(stderr,
                            "ObjHakr: Invalid manifest section entry\n");
                    goto cleanup;
                }

                *field = '\0';
                cursor = field + 1;
            } else if (field) {
                *field = '\0';
            }
        }

        if (parse_number(fields[2], &offset) != 0 ||
            parse_number(fields[3], &size) != 0) {
            fprintf(stderr, "ObjHakr: Invalid section offset or size\n");
            goto cleanup;
        }

        if (strcmp(fields[5], "-") == 0)
            continue;

        if (!valid_section_filename(fields[5])) {
            fprintf(stderr, "ObjHakr: Invalid section filename\n");
            goto cleanup;
        }

        if (offset > binary_size ||
            size > binary_size - offset ||
            size > SIZE_MAX) {
            fprintf(stderr, "ObjHakr: Section exceeds binary bounds\n");
            goto cleanup;
        }

        if (snprintf(section_path, sizeof(section_path),
                     "%s/sections/%s", input_dir, fields[5]) >=
            (int)sizeof(section_path)) {
            fprintf(stderr, "ObjHakr: Section path is too long\n");
            goto cleanup;
        }

        if (read_exact_file(section_path, binary + (size_t)offset,
                            (size_t)size) != 0)
            goto cleanup;
    }

    if (ferror(manifest)) {
        fprintf(stderr, "ObjHakr: Error reading manifest\n");
        goto cleanup;
    }

    /* Apply modified text from text_extracted.txt. */
    if (objhakr_apply_text_edits(input_dir, binary, binary_size) != 0)
        goto cleanup;

    if (write_binary(output, binary, binary_size) != 0)
        goto cleanup;

    printf("ObjHakr: Rebuilt binary written to %s\n", output);
    result = 0;

cleanup:
    if (original)
        fclose(original);

    if (manifest)
        fclose(manifest);

    free(binary);
    return result;
}