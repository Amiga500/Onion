/**
 * @file test_tweaks_bios_check.c
 * @brief Tweaks > Advanced > Diagnostics > BIOS check: the rows the script
 *        writes, read into the page's list (src/tweaks/bios_check_rows.h)
 *
 *  - a row is "kind<TAB>label<TAB>status<TAB>note", "\n" in the note a line
 *    break; a line without a label is not one;
 *  - text longer than a list item holds is cut between characters;
 *  - a file of rows, a line longer than the reader's buffer included;
 *  - the list: the label, the status at its right, the note behind A and
 *    SELECT; one row that says so when the check did not run;
 *  - the real script, run by sh on a card with one console, writes rows the
 *    page reads, with notes that keep their lines in the dialog that shows
 *    them (it joins a single line break: textbox_reflow).
 *
 * Build and run: make -f Makefile.unit test_tweaks_bios_check
 */

#include "onion_test.h"
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

/* Skip production system/lang.h (settings/display/cJSON), as test_list. */
#define SYSTEM_LANG_H__
typedef int lang_hash;
static char **lang_list = NULL;
#ifndef LANG_MAX
#define LANG_MAX 400
#endif

#include "components/list.h"

void SDL_FreeSurface(SDL_Surface *surface)
{
    (void)surface;
}

#include "../src/tweaks/bios_check_rows.h"
#include "theme/render/textbox_fit.h"

#define BIOS_CHECK_SH "../static/build/.tmp_update/script/bios_check.sh"

static char tmp_root[] = "/tmp/onion_test_bios_check_XXXXXX";

static void put(const char *rel, const char *content)
{
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/%s", tmp_root, rel);
    char *slash = strrchr(path, '/');
    *slash = '\0';
    char cmd[PATH_MAX + 16];
    snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", path);
    if (system(cmd) != 0)
        return;
    *slash = '/';
    FILE *f = fopen(path, "w");
    if (f != NULL) {
        fputs(content, f);
        fclose(f);
    }
}

static int shown_count = 0;
static void show_note(void *item)
{
    (void)item;
    shown_count++;
}

// A note as the info dialog writes it: single line breaks joined
static const char *in_the_dialog(const char *note)
{
    static char out[STR_MAX * 2];
    (void)textbox_fit_size; // the header's other function, not used here
    textbox_reflow(note, out, sizeof(out));
    return out;
}

TEST(a_row)
{
    BiosCheckRow row;
    ASSERT_TRUE(bios_check_parseRow(
        "missing\tgba_bios.bin\tmissing\tNeeded by: GBA (gpSP)\\nCopy it to the BIOS folder.\n", &row));
    ASSERT_STREQ(row.label, "gba_bios.bin");
    ASSERT_STREQ(row.status, "missing");
    ASSERT_STREQ(row.note, "Needed by: GBA (gpSP)\nCopy it to the BIOS folder.");

    // Windows line ends, a backslash that is not a line break
    ASSERT_TRUE(bios_check_parseRow("optional\tGB (Gambatte)\t2 optional\ta\\b\\\r\n", &row));
    ASSERT_STREQ(row.status, "2 optional");
    ASSERT_STREQ(row.note, "a\\b\\");
}

TEST(a_row_without_status_or_note)
{
    BiosCheckRow row;
    ASSERT_TRUE(bios_check_parseRow("ok\tNo BIOS file is missing\t\tNothing to copy.\n", &row));
    ASSERT_STREQ(row.label, "No BIOS file is missing");
    ASSERT_STREQ(row.status, "");
    ASSERT_STREQ(row.note, "Nothing to copy.");

    ASSERT_TRUE(bios_check_parseRow("ok\tJust a label", &row));
    ASSERT_STREQ(row.label, "Just a label");
    ASSERT_STREQ(row.status, "");
    ASSERT_STREQ(row.note, "");
}

TEST(not_a_row)
{
    BiosCheckRow row;
    ASSERT_FALSE(bios_check_parseRow("", &row));
    ASSERT_FALSE(bios_check_parseRow("\n", &row));
    ASSERT_FALSE(bios_check_parseRow("missing", &row));
    ASSERT_FALSE(bios_check_parseRow("missing\t\tmissing\tA note without a label\n", &row));
}

TEST(long_text_is_cut_between_characters)
{
    // 254 letters, then a two-byte character across the end of the field
    char line[1024] = "missing\t";
    size_t at = strlen(line);
    memset(line + at, 'a', STR_MAX - 2);
    strcpy(line + at + STR_MAX - 2, "\xC3\xA9tail\tmissing\tnote\n");

    BiosCheckRow row;
    ASSERT_TRUE(bios_check_parseRow(line, &row));
    ASSERT_EQ((int)strlen(row.label), STR_MAX - 2);
    ASSERT_EQ(row.label[STR_MAX - 3], 'a');
    ASSERT_STREQ(row.status, "missing");
    ASSERT_STREQ(row.note, "note");
}

TEST(a_file_of_rows)
{
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/rows", tmp_root);

    FILE *f = fopen(path, "w");
    ASSERT_NOT_NULL(f);
    if (f == NULL)
        return;
    fputs("missing\tfirst.bin\tmissing\tFirst\n", f);
    fputs("\n", f);
    fputs("wanted\tsecond.bin\tmay be needed\tSecond\n", f);
    // A line longer than the reader's buffer: one row, whatever its end
    // looks like, and the next is whole
    fputs("optional\tlong (Core)\t3 optional\t", f);
    for (int i = 0; i < 3000; i++)
        fputc('x', f);
    fputs("\tnot a row\n", f);
    fputs("optional\tlast (Core)\t1 optional\tLast\n", f);
    fclose(f);

    BiosCheckRow *rows = NULL;
    int count = bios_check_readRows(path, &rows);
    ASSERT_EQ(count, 4);
    ASSERT_NOT_NULL(rows);
    if (count == 4 && rows != NULL) {
        ASSERT_STREQ(rows[0].label, "first.bin");
        ASSERT_STREQ(rows[1].status, "may be needed");
        ASSERT_STREQ(rows[2].label, "long (Core)");
        ASSERT_EQ((int)strlen(rows[2].note), STR_MAX - 1);
        ASSERT_STREQ(rows[3].label, "last (Core)");
        ASSERT_STREQ(rows[3].note, "Last");
    }
    free(rows);

    // No file
    rows = NULL;
    snprintf(path, sizeof(path), "%s/none", tmp_root);
    ASSERT_EQ(bios_check_readRows(path, &rows), -1);
    ASSERT_NULL(rows);
}

TEST(no_more_rows_than_the_page_holds)
{
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/many", tmp_root);
    FILE *f = fopen(path, "w");
    ASSERT_NOT_NULL(f);
    if (f == NULL)
        return;
    for (int i = 0; i < BIOS_CHECK_MAX_ROWS + 25; i++)
        fprintf(f, "missing\tfile%d.bin\tmissing\tnote\n", i);
    fclose(f);

    BiosCheckRow *rows = NULL;
    ASSERT_EQ(bios_check_readRows(path, &rows), BIOS_CHECK_MAX_ROWS);
    free(rows);
}

TEST(the_list)
{
    BiosCheckRow rows[2];
    ASSERT_TRUE(bios_check_parseRow("missing\tgba_bios.bin\tmissing\tNeeded by: GBA (gpSP)\\nCopy it.\n", &rows[0]));
    ASSERT_TRUE(bios_check_parseRow("ok\tNo BIOS file is missing\t\tNothing to copy.\n", &rows[1]));

    List list = bios_check_list(rows, 2, show_note);
    ASSERT_TRUE(list._created);
    ASSERT_STREQ(list.title, "BIOS check");
    ASSERT_EQ(list.list_type, LIST_SMALL);
    ASSERT_EQ(list.item_count, 2);
    if (list.item_count == 2) {
        ASSERT_STREQ(list.items[0].label, "gba_bios.bin");
        // The status at the right of the row
        ASSERT_STREQ(list.items[0].description, "missing");
        ASSERT_EQ(list.items[0].item_type, ACTION);
        ASSERT_STREQ(list.items[0].info_note, "Needed by: GBA (gpSP)\nCopy it.");
        ASSERT_STREQ(list.items[1].description, "");

        // SELECT shows a row's note; so does A
        ASSERT_TRUE(list_hasInfoNote(&list));
        shown_count = 0;
        list_activateItem(&list);
        ASSERT_EQ(shown_count, 1);
    }
    list_free(&list);
}

TEST(the_list_when_the_check_did_not_run)
{
    // No rows: the script is missing or failed (-1), or wrote nothing (0)
    for (int count = -1; count <= 0; count++) {
        List list = bios_check_list(NULL, count, show_note);
        ASSERT_EQ(list.item_count, 1);
        if (list.item_count == 1) {
            ASSERT_STREQ(list.items[0].label, "The check could not run");
            ASSERT_TRUE(strlen(list.items[0].info_note) > 0);
        }
        list_free(&list);
    }
}

TEST(the_script_writes_rows_the_page_reads)
{
    put("sd/Emu/INTELLIVISION/config.json",
        "{\n\"label\":\"IntelliVis\",\n\"extlist\":\"int|bin\",\n\"rompath\":\"../../Roms/INTELLIVISION\"\n}\n");
    put("sd/Emu/INTELLIVISION/launch.sh",
        "#!/bin/sh\nHOME=/mnt/SDCARD/RetroArch/ $retroarch -L .retroarch/cores/freeintv_libretro.so \"$1\"\n");
    put("sd/RetroArch/.retroarch/cores/freeintv_libretro.so", "");
    put("sd/RetroArch/.retroarch/cores/freeintv_libretro.info",
        "display_name = \"Mattel - Intellivision (FreeIntv)\"\n"
        "firmware_count = 2\n"
        "firmware0_path = \"exec.bin\"\n"
        "firmware0_opt = \"false\"\n"
        "firmware1_path = \"ecs.bin\"\n"
        "firmware1_opt = \"true\"\n");
    put("sd/Roms/INTELLIVISION/game.int", "");

    char cmd[PATH_MAX * 3];
    snprintf(cmd, sizeof(cmd),
             "BIOS_CHECK_SD='%s/sd' BIOS_CHECK_ROWS='%s/script.rows' sh %s > /dev/null",
             tmp_root, tmp_root, BIOS_CHECK_SH);
    ASSERT_EQ(system(cmd), 0);

    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/script.rows", tmp_root);
    BiosCheckRow *rows = NULL;
    int count = bios_check_readRows(path, &rows);
    ASSERT_EQ(count, 2);
    if (count == 2 && rows != NULL) {
        ASSERT_STREQ(rows[0].label, "exec.bin");
        ASSERT_STREQ(rows[0].status, "missing");
        ASSERT_NOT_NULL(strstr(rows[0].note, "Needed by: IntelliVis (FreeIntv)\n"));
        ASSERT_STREQ(rows[1].label, "IntelliVis (FreeIntv)");
        ASSERT_STREQ(rows[1].status, "1 optional");
        ASSERT_NOT_NULL(strstr(rows[1].note, "\necs.bin"));
        // Who needs the file and where it goes stay apart in the dialog
        ASSERT_STREQ(in_the_dialog(rows[0].note), rows[0].note);
        ASSERT_STREQ(in_the_dialog(rows[1].note), rows[1].note);
    }
    free(rows);
}

int main(void)
{
    if (mkdtemp(tmp_root) == NULL) {
        perror("mkdtemp");
        return 1;
    }
    printf("\n=== Tweaks: BIOS check rows ===\n\n");
    RUN_TEST(a_row);
    RUN_TEST(a_row_without_status_or_note);
    RUN_TEST(not_a_row);
    RUN_TEST(long_text_is_cut_between_characters);
    RUN_TEST(a_file_of_rows);
    RUN_TEST(no_more_rows_than_the_page_holds);
    RUN_TEST(the_list);
    RUN_TEST(the_list_when_the_check_did_not_run);
    RUN_TEST(the_script_writes_rows_the_page_reads);

    char cmd[PATH_MAX + 16];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", tmp_root);
    if (system(cmd) != 0)
        printf("could not remove %s\n", tmp_root);
    TEST_REPORT();
    return test_failures == 0 ? 0 : 1;
}
