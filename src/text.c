/* SPDX-License-Identifier: GPL-2.0 */
/*
 * ObjHakr - Text Extraction and Replacement
 *
 * Copyright (C) CookieOS Developers
 */

#include <objhakr.h>

#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEXT_MIN_LENGTH 4

static int is_printable_text(unsigned char c)
{
    return c >= 0x20 && c <= 0x7e;
}

int objhakr_extract_text(const char *input, const char *output_dir)
{
    FILE *source = NULL;
    FILE *destination = NULL;
    char output_path[4096];

    unsigned char *buffer = NULL;
    long file_size;
    size_t length = 0;
    uint64_t start = 0;

    int result = -1;

    if (!input || !output_dir)
        return -1;

    if (snprintf(output_path, sizeof(output_path),
                 "%s/text_extracted.txt", output_dir) >=
        (int)sizeof(output_path)) {
        fprintf(stderr, "ObjHakr: Text output path is too long\n");
        return -1;
    }

    source = fopen(input, "rb");
    if (!source) {
        fprintf(stderr, "ObjHakr: Cannot open %s: %s\n",
                input, strerror(errno));
        goto cleanup;
    }

    if (fseek(source, 0, SEEK_END) != 0)
        goto cleanup;

    file_size = ftell(source);
    if (file_size < 0)
        goto cleanup;

    if (fseek(source, 0, SEEK_SET) != 0)
        goto cleanup;

    buffer = malloc(file_size ? (size_t)file_size : 1);
    if (!buffer)
        goto cleanup;

    if (fread(buffer, 1, (size_t)file_size, source) !=
        (size_t)file_size) {
        fprintf(stderr, "ObjHakr: Cannot read input binary\n");
        goto cleanup;
    }

    destination = fopen(output_path, "w");
    if (!destination) {
        fprintf(stderr, "ObjHakr: Cannot create %s: %s\n",
                output_path, strerror(errno));
        goto cleanup;
    }

    fprintf(destination,
            "# ObjHakr text extraction v1\n"
            "# OFFSET<TAB>TEXT\n");

    for (uint64_t i = 0; i <= (uint64_t)file_size; i++) {
        if (i < (uint64_t)file_size &&
            is_printable_text(buffer[i])) {
            if (length == 0)
                start = i;

            length++;
            continue;
        }

        if (length >= TEXT_MIN_LENGTH) {
            fprintf(destination, "%llu\t",
                    (unsigned long long)start);

            if (fwrite(buffer + start, 1, length, destination) !=
                length) {
                fprintf(stderr, "ObjHakr: Error writing text output\n");
                goto cleanup;
            }

            fputc('\n', destination);
        }

        length = 0;
    }

    if (fclose(destination) != 0) {
        destination = NULL;
        goto cleanup;
    }

    destination = NULL;

    printf("ObjHakr: Extracted text to %s\n", output_path);
    result = 0;

cleanup:
    if (source)
        fclose(source);

    if (destination)
        fclose(destination);

    free(buffer);
    return result;
}

int objhakr_apply_text_edits(const char *input_dir,
                             unsigned char *binary,
                             size_t binary_size)
{
    char path[4096];
    char *line = NULL;
    size_t line_capacity = 0;

    FILE *file = NULL;
    int result = -1;

    if (!input_dir || !binary)
        return -1;

    if (snprintf(path, sizeof(path),
                 "%s/text_extracted.txt", input_dir) >=
        (int)sizeof(path)) {
        fprintf(stderr, "ObjHakr: Text input path is too long\n");
        return -1;
    }

    file = fopen(path, "r");
    if (!file) {
        fprintf(stderr, "ObjHakr: Cannot open text file %s: %s\n",
                path, strerror(errno));
        return -1;
    }

    while (getline(&line, &line_capacity, file) != -1) {
        char *separator;
        char *end;
        unsigned long long offset;
        size_t text_length;

        if (line[0] == '#' || line[0] == '\n')
            continue;

        line[strcspn(line, "\r\n")] = '\0';

        separator = strchr(line, '\t');
        if (!separator) {
            fprintf(stderr, "ObjHakr: Invalid text entry\n");
            goto cleanup;
        }

        *separator = '\0';
        separator++;

        if (!line[0]) {
            fprintf(stderr, "ObjHakr: Missing text offset\n");
            goto cleanup;
        }

        errno = 0;
        offset = strtoull(line, &end, 10);

        if (errno || *end != '\0') {
            fprintf(stderr, "ObjHakr: Invalid text offset\n");
            goto cleanup;
        }

        text_length = strlen(separator);

        if (offset > binary_size ||
            text_length > binary_size - (size_t)offset) {
            fprintf(stderr, "ObjHakr: Text entry exceeds binary bounds\n");
            goto cleanup;
        }

        for (size_t i = 0; i < text_length; i++) {
            if (!is_printable_text((unsigned char)separator[i])) {
                fprintf(stderr,
                        "ObjHakr: Replacement contains non-printable text\n");
                goto cleanup;
            }
        }

        /*
         * The replacement must have exactly the same length
         * as the original string.
         */
        {
            size_t original_length = 0;

            while ((size_t)offset + original_length < binary_size &&
                   is_printable_text(binary[offset + original_length]))
                original_length++;

            if (original_length != text_length) {
                fprintf(stderr,
                        "ObjHakr: Replacement at offset %llu must "
                        "be exactly %zu bytes\n",
                        offset, original_length);
                goto cleanup;
            }
        }

        memcpy(binary + (size_t)offset, separator, text_length);
    }

    if (ferror(file)) {
        fprintf(stderr, "ObjHakr: Error reading text file\n");
        goto cleanup;
    }

    result = 0;

cleanup:
    free(line);
    fclose(file);
    return result;
}