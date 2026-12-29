// The console has no fonts of its own, and robcodedev's Poppler (0.84, built
// without fontconfig) looks for the 14 that every PDF may only name in folders
// that are not there: their text was not drawn at all. Here it is told where
// the system's are. Any other font that a PDF does not carry (Arial, Verdana)
// Poppler replaces with the nearest of these.

#include <string>

class GooString : public std::string { // as in goo/GooString.h: a string, no more
  public:
    explicit GooString(const char *s) : std::string(s) {}
};
class GlobalParams {
  public:
    void addFontFile(const GooString *name, const GooString *path) __attribute__((weak)); // copies both
};
extern GlobalParams *globalParams __attribute__((weak)); // made when the first PDF is opened

#ifndef PDF_FONTS_DIR
#define PDF_FONTS_DIR "/mnt/SDCARD/.tmp_update/res/fonts/"
#endif

// After a PDF is opened, before a page is drawn
extern "C" void pdf_fonts(void)
{
    static const char *const fonts[][2] = {
        {"Helvetica", "sans.ttf"},
        {"Helvetica-Bold", "sans-bold.ttf"},
        {"Helvetica-Oblique", "sans-italic.ttf"},
        {"Helvetica-BoldOblique", "sans-bold.ttf"},
        {"Times-Roman", "serif.ttf"},
        {"Times-Bold", "serif-bold.ttf"},
        {"Times-Italic", "serif-italic.ttf"},
        {"Times-BoldItalic", "serif-bold.ttf"},
        {"Courier", "DejaVuSansMono.ttf"},
        {"Courier-Bold", "DejaVuSansMono.ttf"},
        {"Courier-Oblique", "DejaVuSansMono.ttf"},
        {"Courier-BoldOblique", "DejaVuSansMono.ttf"},
        {"Symbol", "sans.ttf"},
        {"ZapfDingbats", "DejaVuSansMono.ttf"},
    };
    static bool done;
    // The computer's Poppler has fontconfig, and not these to be called
    if (done || !&globalParams || !globalParams || !&GlobalParams::addFontFile)
        return;
    done = true;
    for (const auto &f : fonts) {
        const GooString name(f[0]), path((std::string(PDF_FONTS_DIR) + f[1]).c_str());
        globalParams->addFontFile(&name, &path);
    }
}
