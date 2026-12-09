#ifndef TWEAKS_BIOS_CHECK_ROWS_H__
#define TWEAKS_BIOS_CHECK_ROWS_H__

// Tweaks > Advanced > Diagnostics > BIOS check: the rows script/bios_check.sh
// writes, read into the page's list. No drawing here, so
// test_tweaks_bios_check runs it on real files.
//
// A row is one line, "kind<TAB>label<TAB>status<TAB>note", and "\n" in the
// note is a line break. The kind (missing, different, wanted, optional, ok)
// is for other readers: the page shows the status.

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "components/list.h"
#include "utils/str.h"

#define BIOS_CHECK_SCRIPT "/mnt/SDCARD/.tmp_update/script/bios_check.sh"
#define BIOS_CHECK_ROWS "/tmp/bios_check.rows"
// A full card with no BIOS at all gives about 80
#define BIOS_CHECK_MAX_ROWS 200

typedef struct {
    char label[STR_MAX];
    char status[STR_MAX];
    char note[STR_MAX];
} BiosCheckRow;

// A field of the row as a list item's text. What does not fit is cut
// between characters (UTF-8), not inside one.
static void _bios_check_field(char *out, const char *from, size_t len, bool line_breaks)
{
    size_t n = 0;
    for (size_t i = 0; i < len; i++) {
        char c = from[i];
        if (line_breaks && c == '\\' && i + 1 < len && from[i + 1] == 'n') {
            c = '\n';
            i++;
        }
        if (n == STR_MAX - 1) {
            while (n > 0 && ((unsigned char)c & 0xC0) == 0x80)
                c = out[--n];
            break;
        }
        out[n++] = c;
    }
    out[n] = '\0';
}

// One line of the file. false: not a row (no label).
bool bios_check_parseRow(const char *line, BiosCheckRow *row)
{
    memset(row, 0, sizeof(*row));

    const char *end = line + strcspn(line, "\r\n");

    const char *label = memchr(line, '\t', end - line);
    if (label == NULL)
        return false;
    label++;
    const char *status = memchr(label, '\t', end - label);
    const char *label_end = status != NULL ? status : end;
    if (label_end == label)
        return false;
    _bios_check_field(row->label, label, label_end - label, false);
    if (status == NULL)
        return true;

    status++;
    const char *note = memchr(status, '\t', end - status);
    _bios_check_field(row->status, status, (note != NULL ? note : end) - status, false);
    if (note != NULL)
        _bios_check_field(row->note, note + 1, end - note - 1, true);
    return true;
}

// The rows of a file, at most BIOS_CHECK_MAX_ROWS, for the caller to free.
// -1: no such file.
int bios_check_readRows(const char *path, BiosCheckRow **rows)
{
    *rows = NULL;

    FILE *file = fopen(path, "r");
    if (file == NULL)
        return -1;

    BiosCheckRow *read = malloc(BIOS_CHECK_MAX_ROWS * sizeof(BiosCheckRow));
    if (read == NULL) {
        fclose(file);
        return -1;
    }

    int count = 0;
    char line[1024];
    while (count < BIOS_CHECK_MAX_ROWS && fgets(line, sizeof(line), file) != NULL) {
        // The rest of a line longer than this is not another row
        if (strchr(line, '\n') == NULL) {
            int c;
            while ((c = fgetc(file)) != EOF && c != '\n')
                ;
        }
        if (bios_check_parseRow(line, &read[count]))
            count++;
    }
    fclose(file);

    *rows = read;
    return count;
}

// The page: a row's label, its status at the right and its note, which
// show_note opens (A; SELECT does so on every page). Without rows (the
// script is missing or failed), one row that says so.
List bios_check_list(const BiosCheckRow *rows, int count, void (*show_note)(void *))
{
    List list = list_createWithTitle(count > 0 ? count : 1, LIST_SMALL, "BIOS check");

    if (count <= 0) {
        list_addItemWithInfoNote(&list,
                                 (ListItem){
                                     .label = "The check could not run",
                                     .action = show_note},
                                 "bios_check.sh failed, or it is missing\n"
                                 "from .tmp_update/script on the SD card.");
        return list;
    }

    for (int i = 0; i < count; i++) {
        ListItem item = {.action = show_note};
        strncpy(item.label, rows[i].label, STR_MAX - 1);
        strncpy(item.description, rows[i].status, STR_MAX - 1);
        list_addItemWithInfoNote(&list, item, rows[i].note);
    }
    return list;
}

#endif // TWEAKS_BIOS_CHECK_ROWS_H__
