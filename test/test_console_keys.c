/**
 * @file test_console_keys.c
 * @brief The keys the user sets in Manage consoles (label, hide, order)
 * kept in a fresh copy of a console's config.json
 * (src/common/utils/console_keys.h).
 *
 * Build and run: make -f Makefile.unit test_console_keys
 */

#include "../src/common/utils/console_keys.h"
#include "onion_test.h"

static cJSON *parse(const char *text)
{
    cJSON *j = cJSON_Parse(text);
    return j;
}

/* The user's name, hide and order replace the package's; the rest is the package's */
TEST(user_keys_replace_the_packages)
{
    cJSON *fresh = parse("{\"label\":\" Search \",\"icon\":\"new.png\",\"hide\":0,\"order\":10}");
    cJSON *user = parse("{\"label\":\"Find\",\"icon\":\"old.png\",\"hide\":1,\"order\":40}");
    ASSERT_TRUE(console_keepUserKeys(fresh, user));
    ASSERT_STREQ(cJSON_GetObjectItem(fresh, "label")->valuestring, "Find");
    ASSERT_EQ(cJSON_GetObjectItem(fresh, "hide")->valueint, 1);
    ASSERT_EQ(cJSON_GetObjectItem(fresh, "order")->valueint, 40);
    ASSERT_STREQ(cJSON_GetObjectItem(fresh, "icon")->valuestring, "new.png");
    cJSON_Delete(fresh);
    cJSON_Delete(user);
}

/* Keys the package doesn't have are added, with their type (true stays true) */
TEST(user_keys_added_when_missing)
{
    cJSON *fresh = parse("{\"label\":\" Search \",\"icon\":\"new.png\"}");
    cJSON *user = parse("{\"label\":\" Search \",\"hide\":true}");
    ASSERT_TRUE(console_keepUserKeys(fresh, user));
    ASSERT_TRUE(cJSON_IsTrue(cJSON_GetObjectItem(fresh, "hide")));
    ASSERT_TRUE(cJSON_GetObjectItem(fresh, "order") == NULL);
    cJSON_Delete(fresh);
    cJSON_Delete(user);
}

/* Not objects: nothing done, false */
TEST(not_objects_refused)
{
    cJSON *fresh = parse("{\"label\":\"A\"}");
    cJSON *array = parse("[1,2]");
    ASSERT_FALSE(console_keepUserKeys(fresh, NULL));
    ASSERT_FALSE(console_keepUserKeys(NULL, fresh));
    ASSERT_FALSE(console_keepUserKeys(fresh, array));
    ASSERT_STREQ(cJSON_GetObjectItem(fresh, "label")->valuestring, "A");
    cJSON_Delete(fresh);
    cJSON_Delete(array);
}

int main(void)
{
    RUN_TEST(user_keys_replace_the_packages);
    RUN_TEST(user_keys_added_when_missing);
    RUN_TEST(not_objects_refused);
    TEST_REPORT();
    return test_failures;
}
