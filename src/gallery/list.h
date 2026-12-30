#ifndef GALLERY_LIST_H__
#define GALLERY_LIST_H__

// The pictures of a folder and of those in it, each with the way to it from
// there: "GBA/one.png". Include after fileExplorer/files.h.

#define GL_DEPTH 8

static bool gl_is_picture(const char *name)
{
    static const char *const kinds[] = {".png", ".jpg", ".jpeg", ".gif", ".bmp"};
    const char *dot = strrchr(name, '.');
    for (int i = 0; dot && i < 5; i++)
        if (!strcasecmp(dot, kinds[i]))
            return true;
    return false;
}

static void gl_folder(FeList *l, const char *dir, const char *in, bool dates, int depth)
{
    char path[FE_PATH], name[FE_PATH];
    if (!fe_join(path, dir, in))
        return;
    DIR *d = opendir(path);
    struct dirent *e;
    while (d && (e = readdir(d))) {
        if (e->d_name[0] == '.')
            continue;
        if (!in[0])
            snprintf(name, sizeof(name), "%s", e->d_name);
        else if (!fe_join(name, in, e->d_name))
            continue;
        FeItem it = {.name = name, .dir = e->d_type == DT_DIR};
        if (e->d_type == DT_UNKNOWN)
            fe_item_read(dir, &it);
        if (it.dir) {
            if (depth < GL_DEPTH)
                gl_folder(l, dir, name, dates, depth + 1);
        }
        else if (gl_is_picture(name)) {
            FeItem *to = fe_list_add(l, name);
            if (to && dates)
                fe_item_read(dir, to);
        }
    }
    if (d)
        closedir(d);
}

static void gl_read(FeList *l, const char *dir, bool by_name)
{
    fe_list_free(l);
    gl_folder(l, dir, "", !by_name, 0);
    fe_list_sort(l, by_name ? FE_BY_NAME : FE_BY_DATE);
}

// The way to one with another name: to, FE_PATH long. The folder stays
static bool gl_renamed(const char *was, const char *name, char *to)
{
    const char *slash = strrchr(was, '/');
    const int n = snprintf(to, FE_PATH, "%.*s%s", slash ? (int)(slash - was) + 1 : 0, was, name);
    return n > 0 && n < FE_PATH;
}

#endif // GALLERY_LIST_H__
