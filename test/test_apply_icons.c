/**
 * @file test_apply_icons.c
 * @brief Unit tests for src/common/utils/apply_icons.h
 *
 * Tests the pure-logic icon helper functions: icons_getIconMode,
 * icons_getIconNameFormat, icons_getIconPathFormat, and
 * icons_getSelectedIconPathFormat.
 *
 * Tests the production header (no local copy).
 *
 * Build and run: make -f Makefile.unit test_apply_icons
 */

#include "onion_test.h"
#include <string.h>

/* Production code: the icon helpers from utils/apply_icons.h (links file.c,
 * str.c, log.c and cJSON for the JSON-based helpers it also defines). */
/* On a card of the tests' own: a folder of the current one. */
#define ICONS_SDCARD "sd"
#include "utils/apply_icons.h"

/* ---- icons_getIconMode ---- */

TEST(icon_mode_emu_path) {
    ASSERT_EQ(icons_getIconMode(ICONS_SDCARD "/Emu/GBA/config.json"), ICON_MODE_EMU);
}

TEST(icon_mode_app_path) {
    ASSERT_EQ(icons_getIconMode(ICONS_SDCARD "/App/Clock/config.json"), ICON_MODE_APP);
}

TEST(icon_mode_rapp_path) {
    ASSERT_EQ(icons_getIconMode(ICONS_SDCARD "/RApp/Terminal/config.json"), ICON_MODE_RAPP);
}

TEST(icon_mode_unknown_defaults_to_emu) {
    ASSERT_EQ(icons_getIconMode("/some/other/path"), ICON_MODE_EMU);
}

TEST(icon_mode_app_exact_prefix) {
    /* Exact prefix match (no trailing slash) */
    ASSERT_EQ(icons_getIconMode(ICONS_SDCARD "/App"), ICON_MODE_APP);
}

TEST(icon_mode_rapp_exact_prefix) {
    ASSERT_EQ(icons_getIconMode(ICONS_SDCARD "/RApp"), ICON_MODE_RAPP);
}

TEST(icon_mode_emu_exact_prefix) {
    ASSERT_EQ(icons_getIconMode(ICONS_SDCARD "/Emu"), ICON_MODE_EMU);
}

TEST(icon_mode_case_sensitive) {
    /* Paths are case-sensitive */
    ASSERT_EQ(icons_getIconMode(ICONS_SDCARD "/app/Clock"), ICON_MODE_EMU);
    ASSERT_EQ(icons_getIconMode(ICONS_SDCARD "/APP/Clock"), ICON_MODE_EMU);
}

/* ---- icons_getIconNameFormat ---- */

TEST(icon_name_format_emu) {
    ASSERT_STREQ(icons_getIconNameFormat(ICON_MODE_EMU), "%s");
}

TEST(icon_name_format_app) {
    ASSERT_STREQ(icons_getIconNameFormat(ICON_MODE_APP), "app/%s");
}

TEST(icon_name_format_rapp) {
    ASSERT_STREQ(icons_getIconNameFormat(ICON_MODE_RAPP), "rapp/%s");
}

/* ---- icons_getIconPathFormat ---- */

TEST(icon_path_format_emu) {
    ASSERT_STREQ(icons_getIconPathFormat(ICON_MODE_EMU), "%s/%s.png");
}

TEST(icon_path_format_app) {
    ASSERT_STREQ(icons_getIconPathFormat(ICON_MODE_APP), "%s/app/%s.png");
}

TEST(icon_path_format_rapp) {
    ASSERT_STREQ(icons_getIconPathFormat(ICON_MODE_RAPP), "%s/rapp/%s.png");
}

/* ---- icons_getSelectedIconPathFormat ---- */

TEST(sel_icon_path_format_emu) {
    ASSERT_STREQ(icons_getSelectedIconPathFormat(ICON_MODE_EMU), "%s/sel/%s.png");
}

TEST(sel_icon_path_format_app) {
    ASSERT_STREQ(icons_getSelectedIconPathFormat(ICON_MODE_APP), "%s/app/sel/%s.png");
}

TEST(sel_icon_path_format_rapp) {
    ASSERT_STREQ(icons_getSelectedIconPathFormat(ICON_MODE_RAPP), "%s/rapp/sel/%s.png");
}

/* ---- snprintf integration: formats produce expected paths ---- */

TEST(icon_path_format_produces_correct_path) {
    char buf[256];
    snprintf(buf, sizeof(buf), icons_getIconPathFormat(ICON_MODE_APP),
             ICONS_SDCARD "/Icons/Default", "GBA");
    ASSERT_STREQ(buf, ICONS_SDCARD "/Icons/Default/app/GBA.png");
}

TEST(sel_icon_path_format_produces_correct_path) {
    char buf[256];
    snprintf(buf, sizeof(buf), icons_getSelectedIconPathFormat(ICON_MODE_RAPP),
             ICONS_SDCARD "/Icons/MyPack", "Terminal");
    ASSERT_STREQ(buf, ICONS_SDCARD "/Icons/MyPack/rapp/sel/Terminal.png");
}

TEST(emu_path_format_produces_correct_path) {
    char buf[256];
    snprintf(buf, sizeof(buf), icons_getIconPathFormat(ICON_MODE_EMU),
             ICONS_SDCARD "/Icons/Default", "SNES");
    ASSERT_STREQ(buf, ICONS_SDCARD "/Icons/Default/SNES.png");
}

/* ---- main ---- */

/* ---- _saveConfigFile: config.json replaced whole, never cut ---- */

TEST(save_config_replaces_the_file_whole) {
    char dir[] = "/tmp/onion_icons_XXXXXX";
    ASSERT_NOT_NULL(mkdtemp(dir));
    char path[64];
    snprintf(path, sizeof(path), "%s/config.json", dir);
    FILE *fp = fopen(path, "w");
    fputs("{\"label\":\"old\"}", fp);
    fclose(fp);

    _saveConfigFile(path, "{\"label\":\"new\"}");
    char buf[64] = "";
    fp = fopen(path, "r");
    ASSERT_NOT_NULL(fp);
    ASSERT_NOT_NULL(fgets(buf, sizeof(buf), fp));
    fclose(fp);
    ASSERT_STREQ(buf, "{\"label\":\"new\"}");

    _saveConfigFile(path, NULL); /* a config that did not parse: left alone */
    fp = fopen(path, "r");
    ASSERT_NOT_NULL(fgets(buf, sizeof(buf), fp));
    fclose(fp);
    ASSERT_STREQ(buf, "{\"label\":\"new\"}");

    /* a folder that cannot be written: no crash, nothing changed */
    char missing[96];
    snprintf(missing, sizeof(missing), "%s/no/such/config.json", dir);
    _saveConfigFile(missing, "{}");
    ASSERT_FALSE(exists(missing));

    remove(path);
    rmdir(dir);
}

/* ---- the packs on the consoles and the apps ---- */

static void sd_put(const char *path, const char *text)
{
    char cmd[STR_MAX];
    snprintf(cmd, sizeof(cmd), "mkdir -p \"$(dirname \"%s\")\"", path);
    ASSERT_EQ(system(cmd), 0);
    FILE *fp = fopen(path, "w");
    ASSERT_NOT_NULL(fp);
    fputs(text, fp);
    fclose(fp);
}

static const char *sd_icon(const char *config_path)
{
    static char icon[STR_MAX];
    icon[0] = '\0';
    cJSON *config = json_load(config_path);
    json_getString(config, "icon", icon);
    cJSON_Delete(config);
    return icon;
}

#define SILKY "sd/Themes/Silky RedOnion/icons"
#define OTHER "sd/Themes/Other/icons"

static char sd_home[] = "/tmp/onion_packs_XXXXXX";

/* Two consoles' worth of files, as on a card with Silky RedOnion applied */
static void sd_make(void)
{
    ASSERT_EQ(system("rm -rf sd"), 0);
    sd_put("sd/.tmp_update/config/active_icon_pack", SILKY);
    sd_put("sd/Icons/Default/gba.png", "");
    sd_put("sd/Icons/Default/app/tweaks.png", "");
    sd_put("sd/Icons/Default/app/guest_on.png", "");
    sd_put("sd/Icons/Default/app/onlydefault.png", "");
    sd_put("sd/Icons/Default/rapp/fbneo.png", "");
    sd_put(SILKY "/gba.png", "");
    sd_put(SILKY "/app/tweaks.png", "");
    sd_put(SILKY "/app/guest_on.png", "");
    sd_put(SILKY "/app/redamp.png", "");
    sd_put(OTHER "/gba.png", "");
    sd_put(OTHER "/app/tweaks.png", "");
    sd_put("sd/Emu/GBA/config.json", "{\"icon\":\"" SILKY "/gba.png\"}");
    sd_put("sd/RApp/FBNEO/config.json", "{\"icon\":\"x/fbneo.png\"}");
    sd_put("sd/App/Tweaks/config.json", "{\"label\":\"T\",\"icon\":\"" OTHER "/app/tweaks.png\"}");
    sd_put("sd/App/RedAmp/config.json", "{\"icon\":\"sd/Icons/Default/app/redamp.png\"}");
    sd_put("sd/App/Only/config.json", "{\"icon\":\"x/onlydefault.png\"}");
    sd_put("sd/App/Mine/config.json", "{\"icon\":\"sd/App/Mine/mine.png\"}");
    sd_put("sd/App/Guest_Mode/data/configON.json", "{\"icon\":\"x/guest_on.png\"}");
}

TEST(theme_without_icons_keeps_the_apps_in_colour) {
    sd_make();
    apply_defaultIcons(SILKY);
    ASSERT_STREQ(sd_icon("sd/App/Tweaks/config.json"), SILKY "/app/tweaks.png");
    ASSERT_STREQ(sd_icon("sd/App/RedAmp/config.json"), SILKY "/app/redamp.png");
    ASSERT_STREQ(sd_icon("sd/App/Guest_Mode/data/configON.json"), SILKY "/app/guest_on.png");
    /* an icon only Default has, and an app with its own */
    ASSERT_STREQ(sd_icon("sd/App/Only/config.json"), "sd/Icons/Default/app/onlydefault.png");
    ASSERT_STREQ(sd_icon("sd/App/Mine/config.json"), "sd/App/Mine/mine.png");
    /* the consoles and the Expert systems as before */
    ASSERT_STREQ(sd_icon("sd/Emu/GBA/config.json"), "sd/Icons/Default/gba.png");
    ASSERT_STREQ(sd_icon("sd/RApp/FBNEO/config.json"), "sd/Icons/Default/rapp/fbneo.png");
    char pack[STR_MAX] = "";
    ASSERT_TRUE(file_read_line(ACTIVE_ICON_PACK, pack, sizeof(pack)));
    ASSERT_STREQ(pack, "sd/Icons/Default");
}

TEST(app_updated_later_gets_the_same_icons) {
    sd_make();
    apply_defaultIcons(SILKY);
    sd_put("sd/App/Tweaks/config.json", "{\"icon\":\"sd/Icons/Default/app/tweaks.png\"}");
    ASSERT_TRUE(apply_singleIcon("sd/App/Tweaks/config.json"));
    ASSERT_STREQ(sd_icon("sd/App/Tweaks/config.json"), SILKY "/app/tweaks.png");
    /* a console: the active pack */
    sd_put("sd/Emu/GBA/config.json", "{\"icon\":\"x/gba.png\"}");
    ASSERT_TRUE(apply_singleIcon("sd/Emu/GBA/config.json"));
    ASSERT_STREQ(sd_icon("sd/Emu/GBA/config.json"), "sd/Icons/Default/gba.png");
}

TEST(a_pack_chosen_is_for_the_apps_too) {
    sd_make();
    apply_defaultIcons(SILKY);
    ASSERT_TRUE(is_file(ACTIVE_APP_ICON_PACK));
    apply_iconPack(ICON_PACK_DEFAULT, false); /* Tweaks, Default by choice */
    ASSERT_FALSE(is_file(ACTIVE_APP_ICON_PACK));
    ASSERT_STREQ(sd_icon("sd/App/Tweaks/config.json"), "sd/Icons/Default/app/tweaks.png");
    ASSERT_TRUE(apply_singleIcon("sd/App/Tweaks/config.json"));
    ASSERT_STREQ(sd_icon("sd/App/Tweaks/config.json"), "sd/Icons/Default/app/tweaks.png");

    apply_defaultIcons(SILKY);
    apply_iconPack(OTHER, true); /* a theme with its icons */
    ASSERT_FALSE(is_file(ACTIVE_APP_ICON_PACK));
    ASSERT_STREQ(sd_icon("sd/App/Tweaks/config.json"), OTHER "/app/tweaks.png");
    ASSERT_STREQ(sd_icon("sd/Emu/GBA/config.json"), OTHER "/gba.png");
}

TEST(silky_not_on_the_card_all_default) {
    sd_make();
    ASSERT_EQ(system("rm -rf 'sd/Themes/Silky RedOnion'"), 0);
    apply_defaultIcons(SILKY);
    ASSERT_STREQ(sd_icon("sd/App/Tweaks/config.json"), "sd/Icons/Default/app/tweaks.png");
    ASSERT_FALSE(is_file(ACTIVE_APP_ICON_PACK));

    /* removed afterwards: the active pack, no missing picture */
    sd_make();
    apply_defaultIcons(SILKY);
    ASSERT_EQ(system("rm -rf 'sd/Themes/Silky RedOnion'"), 0);
    ASSERT_TRUE(apply_singleIcon("sd/App/Tweaks/config.json"));
    ASSERT_STREQ(sd_icon("sd/App/Tweaks/config.json"), "sd/Icons/Default/app/tweaks.png");
}

int main(void)
{
    printf("\n=== apply_icons.h Unit Tests ===\n\n");

    RUN_TEST(icon_mode_emu_path);
    RUN_TEST(icon_mode_app_path);
    RUN_TEST(icon_mode_rapp_path);
    RUN_TEST(icon_mode_unknown_defaults_to_emu);
    RUN_TEST(icon_mode_app_exact_prefix);
    RUN_TEST(icon_mode_rapp_exact_prefix);
    RUN_TEST(icon_mode_emu_exact_prefix);
    RUN_TEST(icon_mode_case_sensitive);

    RUN_TEST(icon_name_format_emu);
    RUN_TEST(icon_name_format_app);
    RUN_TEST(icon_name_format_rapp);

    RUN_TEST(icon_path_format_emu);
    RUN_TEST(icon_path_format_app);
    RUN_TEST(icon_path_format_rapp);

    RUN_TEST(sel_icon_path_format_emu);
    RUN_TEST(sel_icon_path_format_app);
    RUN_TEST(sel_icon_path_format_rapp);

    RUN_TEST(icon_path_format_produces_correct_path);
    RUN_TEST(sel_icon_path_format_produces_correct_path);
    RUN_TEST(emu_path_format_produces_correct_path);
    RUN_TEST(save_config_replaces_the_file_whole);

    if (mkdtemp(sd_home) == NULL || chdir(sd_home) != 0)
        return 1;
    RUN_TEST(theme_without_icons_keeps_the_apps_in_colour);
    RUN_TEST(app_updated_later_gets_the_same_icons);
    RUN_TEST(a_pack_chosen_is_for_the_apps_too);
    RUN_TEST(silky_not_on_the_card_all_default);
    if (chdir("/") == 0 && strncmp(sd_home, "/tmp/onion_packs_", 17) == 0) {
        char cmd[64];
        snprintf(cmd, sizeof(cmd), "rm -r %s", sd_home);
        if (system(cmd) != 0)
            printf("left: %s\n", sd_home);
    }

    TEST_REPORT();
    return test_failures;
}
