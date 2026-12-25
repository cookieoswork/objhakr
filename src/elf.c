/* SPDX-License-Identifier: GPL-2.0 */
/*
 * ObjHakr - ELF Section Extraction
 *
 * Copyright (C) CookieOS Developers
 */

#include <elf.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <limits.h>

#include <objhakr.h>

struct section_info {
    uint64_t offset;
    uint64_t size;
    uint32_t type;
    uint32_t name_offset;
};

static int valid_range(uint64_t offset, uint64_t size, size_t file_size)
{
    return offset <= file_size && size <= file_size - offset;
}

static int make_directory(const char *path)
{
    if (mkdir(path, 0755) == 0)
        return 0;

    if (errno == EEXIST) {
        struct stat st;

        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
            return 0;
    }

    perror(path);
    return -1;
}

static int write_data(const char *path, const void *data, size_t size)
{
    FILE *file = fopen(path, "wb");

    if (!file) {
        perror(path);
        return -1;
    }

    if (size && fwrite(data, 1, size, file) != size) {
        perror(path);
        fclose(file);
        return -1;
    }

    if (fclose(file) != 0) {
        perror(path);
        return -1;
    }

    return 0;
}

static char *get_basename(const char *path)
{
    const char *base = strrchr(path, '/');

    return strdup(base ? base + 1 : path);
}

static int extract_elf(const unsigned char *data, size_t file_size,
                       const char *output)
{
    struct section_info *sections = NULL;
    const char *string_table;
    size_t string_table_size;
    uint64_t section_offset;
    uint16_t section_entry_size;
    uint16_t section_count;
    uint16_t string_index;
    int is_64;
    int ret = -1;
    FILE *manifest = NULL;
    char path[PATH_MAX];

    if (file_size < EI_NIDENT ||
        memcmp(data, ELFMAG, SELFMAG) != 0) {
        fprintf(stderr, "ObjHakr: Not an ELF file\n");
        return -1;
    }

    if (data[EI_DATA] != ELFDATA2LSB) {
        fprintf(stderr, "ObjHakr: Only little-endian ELF is supported\n");
        return -1;
    }

    is_64 = data[EI_CLASS] == ELFCLASS64;

    if (!is_64 && data[EI_CLASS] != ELFCLASS32) {
        fprintf(stderr, "ObjHakr: Unsupported ELF class\n");
        return -1;
    }

    if (is_64) {
        Elf64_Ehdr ehdr;

        if (file_size < sizeof(ehdr))
            return -1;

        memcpy(&ehdr, data, sizeof(ehdr));

        section_offset = ehdr.e_shoff;
        section_entry_size = ehdr.e_shentsize;
        section_count = ehdr.e_shnum;
        string_index = ehdr.e_shstrndx;

        if (section_entry_size != sizeof(Elf64_Shdr)) {
            fprintf(stderr, "ObjHakr: Invalid ELF64 section header size\n");
            return -1;
        }
    } else {
        Elf32_Ehdr ehdr;

        if (file_size < sizeof(ehdr))
            return -1;

        memcpy(&ehdr, data, sizeof(ehdr));

        section_offset = ehdr.e_shoff;
        section_entry_size = ehdr.e_shentsize;
        section_count = ehdr.e_shnum;
        string_index = ehdr.e_shstrndx;

        if (section_entry_size != sizeof(Elf32_Shdr)) {
            fprintf(stderr, "ObjHakr: Invalid ELF32 section header size\n");
            return -1;
        }
    }

    if (!section_count || string_index >= section_count) {
        fprintf(stderr, "ObjHakr: Unsupported or missing section table\n");
        return -1;
    }

    if (!valid_range(section_offset,
                     (uint64_t)section_entry_size * section_count,
                     file_size)) {
        fprintf(stderr, "ObjHakr: Section table is outside the file\n");
        return -1;
    }

    sections = calloc(section_count, sizeof(*sections));

    if (!sections)
        return -1;

    for (unsigned int i = 0; i < section_count; i++) {
        if (is_64) {
            Elf64_Shdr shdr;

            memcpy(&shdr,
                   data + section_offset + i * section_entry_size,
                   sizeof(shdr));

            sections[i].offset = shdr.sh_offset;
            sections[i].size = shdr.sh_size;
            sections[i].type = shdr.sh_type;
            sections[i].name_offset = shdr.sh_name;
        } else {
            Elf32_Shdr shdr;

            memcpy(&shdr,
                   data + section_offset + i * section_entry_size,
                   sizeof(shdr));

            sections[i].offset = shdr.sh_offset;
            sections[i].size = shdr.sh_size;
            sections[i].type = shdr.sh_type;
            sections[i].name_offset = shdr.sh_name;
        }
    }

    if (sections[string_index].type != SHT_STRTAB ||
        !valid_range(sections[string_index].offset,
                     sections[string_index].size, file_size)) {
        fprintf(stderr, "ObjHakr: Invalid section-name string table\n");
        goto out;
    }

    string_table = (const char *)data + sections[string_index].offset;
    string_table_size = sections[string_index].size;

    if (make_directory(output))
        goto out;

    if (snprintf(path, sizeof(path), "%s/sections", output) >=
        (int)sizeof(path))
        goto out;

    if (make_directory(path))
        goto out;

    if (snprintf(path, sizeof(path), "%s/original.bin", output) >=
        (int)sizeof(path))
        goto out;

    if (write_data(path, data, file_size))
        goto out;

    if (snprintf(path, sizeof(path), "%s/manifest.txt", output) >=
        (int)sizeof(path))
        goto out;

    manifest = fopen(path, "w");

    if (!manifest) {
        perror(path);
        goto out;
    }

    fprintf(manifest, "OBJHAKR_MANIFEST 1\n");
    fprintf(manifest, "FORMAT ELF\n");
    fprintf(manifest, "CLASS %s\n", is_64 ? "ELF64" : "ELF32");
    fprintf(manifest, "SECTIONS %u\n", section_count);
    fprintf(manifest, "# index name offset size type file\n");

    for (unsigned int i = 0; i < section_count; i++) {
        char section_path[PATH_MAX];
        char section_file[32];
        const char *name = "<invalid>";
        char safe_name[128];
        size_t j;

        if (sections[i].name_offset < string_table_size) {
            name = string_table + sections[i].name_offset;

            if (!memchr(name, '\0',
                        string_table_size - sections[i].name_offset))
                name = "<invalid>";
        }

        for (j = 0; j < sizeof(safe_name) - 1 && name[j]; j++) {
            unsigned char c = (unsigned char)name[j];

            safe_name[j] = (c >= 32 && c <= 126 && c != '\t')
                         ? (char)c : '_';
        }

        safe_name[j] = '\0';

        snprintf(section_file, sizeof(section_file),
                 "sec-%04u.bin", i);

        if (sections[i].type != SHT_NOBITS) {
            if (!valid_range(sections[i].offset,
                             sections[i].size, file_size)) {
                fprintf(stderr,
                        "ObjHakr: Section %u is outside the file\n", i);
                goto out;
            }

            if (snprintf(section_path, sizeof(section_path),
                         "%s/sections/%s", output, section_file) >=
                (int)sizeof(section_path))
                goto out;

            if (write_data(section_path,
                           data + sections[i].offset,
                           sections[i].size))
                goto out;
        }

        fprintf(manifest, "%u\t%s\t%llu\t%llu\t%u\t%s\n",
                i, safe_name,
                (unsigned long long)sections[i].offset,
                (unsigned long long)sections[i].size,
                sections[i].type,
                sections[i].type == SHT_NOBITS ? "-" : section_file);
    }

    if (fclose(manifest) != 0) {
        manifest = NULL;
        perror("ObjHakr: Closing manifest");
        goto out;
    }

    manifest = NULL;
    ret = 0;

out:
    if (manifest)
        fclose(manifest);

    free(sections);
    return ret;
}

int objhakr_extract_file(const char *input, const char *output)
{
    FILE *file = NULL;
    unsigned char *data = NULL;
    long file_length;
    char *base = NULL;
    char output_path[PATH_MAX];
    int ret = -1;

    file = fopen(input, "rb");

    if (!file) {
        perror(input);
        return -1;
    }

    if (fseek(file, 0, SEEK_END) != 0)
        goto fail;

    file_length = ftell(file);

    if (file_length < 0 ||
        fseek(file, 0, SEEK_SET) != 0)
        goto fail;

    data = malloc(file_length ? (size_t)file_length : 1);

    if (!data)
        goto fail;

    if (fread(data, 1, (size_t)file_length, file) !=
        (size_t)file_length)
        goto fail;

    if (fclose(file) != 0) {
        file = NULL;
        goto fail;
    }

    file = NULL;

    if (make_directory(output))
        goto fail;

    base = get_basename(input);

    if (!base)
        goto fail;

    for (char *p = base; *p; p++) {
        if (*p == '/' || *p == '\\')
            *p = '_';
    }

    if (snprintf(output_path, sizeof(output_path),
                 "%s/%s.objhakr", output, base) >=
        (int)sizeof(output_path))
        goto fail;

    ret = extract_elf(data, (size_t)file_length, output_path);

    if (ret == 0) {
        if (objhakr_extract_text(input, output_path) != 0)
            ret = -1;
    }

    free(base);
    free(data);

    return ret;

fail:
    if (file)
        fclose(file);

    free(base);
    free(data);

    fprintf(stderr, "ObjHakr: Failed to process %s\n", input);
    return -1;
}