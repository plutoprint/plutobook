#include "plutogfx.h"
#include "plutogfx-array.h"
#include "plutogfx-parser-utils.h"

#include <hb.h>
#include <hb-ot.h>

#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

typedef enum {
    GENERIC_UNKNOWN = 0,
    GENERIC_SANS_SERIF,
    GENERIC_SERIF,
    GENERIC_MONOSPACE,
    GENERIC_CURSIVE,
    GENERIC_FANTASY,
    GENERIC_EMOJI,
    GENERIC_COUNT
} generic_id_t;

typedef enum {
    CJK_UNKNOWN = 0,
    CJK_JAPANESE,
    CJK_KOREAN,
    CJK_SIMPLIFIED,
    CJK_TRADITIONAL,
    CJK_HONG_KONG
} cjk_id_t;

typedef enum {
    RANK_SANS_SERIF,
    RANK_SERIF,
    RANK_PREFERRED,
    RANK_NOTO,
    RANK_OTHER,
    RANK_MONOSPACE,
    RANK_BROAD,
    RANK_COLOR,
    RANK_HIDDEN,
    RANK_LAST_RESORT,
    RANK_COUNT
} rank_id_t;

typedef struct {
    uint32_t first;
    uint32_t last;
} fontdb_range_t;

PLUTOGFX_ARRAY_TYPEDEF(fontdb_range_t, fontdb_range_array_t);

typedef struct {
    char* filename;
    char* full_name;
    char* postscript_name;
    char** families;
    int num_families;
    int index;
    float min_weight;
    float max_weight;
    float min_width;
    float max_width;
    float min_slope;
    float max_slope;
    bool italic;
    bool has_color;
    bool monospace;
    bool serif;
    bool hidden;
    bool has_ranges;
    bool broken;
    rank_id_t rank;
    int priority;
    fontdb_range_array_t ranges;
    plutogfx_font_face_t* font_face;
} fontdb_face_t;

PLUTOGFX_ARRAY_TYPEDEF(fontdb_face_t*, fontdb_face_array_t);

struct _plutogfx_fontdb {
    fontdb_face_array_t faces;
    fontdb_face_array_t order;
    char* generics[GENERIC_COUNT];
};

static const char* default_generics[GENERIC_COUNT][7] = {
    { NULL },
    { "DejaVu Sans", "Noto Sans", "Liberation Sans", "Helvetica", "Arial", NULL },
    { "DejaVu Serif", "Noto Serif", "Liberation Serif", "Times", "Times New Roman", NULL },
    { "DejaVu Sans Mono", "Noto Sans Mono", "Liberation Mono", "Menlo", "Consolas", "Courier New", NULL },
    { "Apple Chancery", "Comic Sans MS", "Comic Neue", "URW Chancery L", NULL },
    { "Papyrus", "Impact", NULL },
    { "Noto Color Emoji", "Apple Color Emoji", "Segoe UI Emoji", "Twemoji", NULL }
};

static const char* metric_equivalents[][7] = {
    {
        "Arial", "Helvetica", "Liberation Sans",
        "Arimo", "Albany AMT", "Albany", NULL
    },
    {
        "Times New Roman", "Times", "Liberation Serif",
        "Tinos", "Thorndale AMT", "Thorndale", NULL
    },
    {
        "Courier New", "Courier", "Liberation Mono",
        "Cousine", "Cumberland AMT", "Cumberland", NULL
    },
    { "Cambria", "Caladea", NULL },
    { "Calibri", "Carlito", NULL },
    { "Symbol", "Symbol Neu", NULL }
};

static const char* serif_families[] = {
    "Times", "Times New Roman", "Songti SC", "Songti TC",
    "Hiragino Mincho ProN", "Hiragino Mincho Pro", "AppleMyungjo",
    "SimSun", "PMingLiU", "MingLiU", "Batang", "Yu Mincho",
    "MS Mincho", "ITF Devanagari", "Khmer MN", NULL
};

static const char* preferred_families[] = {
    "Thonburi", "Leelawadee UI", "Geeza Pro",
    "ITF Devanagari", "Kohinoor Devanagari", "Nirmala UI",
    "Kohinoor Bangla", "Tamil Sangam MN", "Khmer MN", "Khmer Sangam MN",
    "PingFang SC", "Songti SC", "Microsoft YaHei", "SimSun",
    "Hiragino Sans", "Hiragino Mincho ProN",
    "Apple SD Gothic Neo", "AppleMyungjo", NULL
};

static const char* broad_families[] = {
    "FreeSans", "FreeSerif", "FreeMono", "Arial Unicode MS", "Code2000", NULL
};

static const char* cjk_sans_families[][7] = {
    { NULL },
    {
        "Noto Sans CJK JP", "Source Han Sans JP", "Hiragino Sans",
        "Hiragino Kaku Gothic ProN", "Yu Gothic", "Meiryo", NULL
    },
    {
        "Noto Sans CJK KR", "Source Han Sans KR",
        "Apple SD Gothic Neo", "Malgun Gothic", NULL
    },
    {
        "Noto Sans CJK SC", "Source Han Sans SC",
        "PingFang SC", "Microsoft YaHei", NULL
    },
    {
        "Noto Sans CJK TC", "Source Han Sans TC",
        "PingFang TC", "Microsoft JhengHei", NULL
    },
    {
        "Noto Sans CJK HK", "Source Han Sans HK", "PingFang HK",
        "Noto Sans CJK TC", "Microsoft JhengHei", NULL
    }
};

static const char* cjk_serif_families[][7] = {
    { NULL },
    {
        "Noto Serif CJK JP", "Source Han Serif JP", "Hiragino Mincho ProN",
        "Yu Mincho", "MS Mincho", NULL
    },
    {
        "Noto Serif CJK KR", "Source Han Serif KR",
        "AppleMyungjo", "Batang", NULL
    },
    {
        "Noto Serif CJK SC", "Source Han Serif SC",
        "Songti SC", "SimSun", NULL
    },
    {
        "Noto Serif CJK TC", "Source Han Serif TC",
        "Songti TC", "PMingLiU", NULL
    },
    {
        "Noto Serif CJK HK", "Source Han Serif HC",
        "Noto Serif CJK TC", "Songti TC", "PMingLiU", NULL
    }
};

static const char* cjk_mono_families[][7] = {
    { NULL },
    { "Noto Sans Mono CJK JP", NULL },
    { "Noto Sans Mono CJK KR", NULL },
    { "Noto Sans Mono CJK SC", NULL },
    { "Noto Sans Mono CJK TC", NULL },
    { "Noto Sans Mono CJK HK", "Noto Sans Mono CJK TC", NULL }
};

static bool equals_ignoring_case(const char* a, const char* b)
{
    while(*a && *b) {
        if(plutogfx_to_lower(*a) != plutogfx_to_lower(*b))
            return false;
        ++a;
        ++b;
    }

    return *a == *b;
}

static bool in_list(const char** families, const char* family)
{
    for(int i = 0; families[i]; i++) {
        if(equals_ignoring_case(families[i], family)) {
            return true;
        }
    }

    return false;
}

static char* join_path(const char* dir, const char* name)
{
    size_t dir_length = strlen(dir);
    size_t name_length = strlen(name);
    char* path = malloc(dir_length + name_length + 2);
    memcpy(path, dir, dir_length);
    path[dir_length] = '/';
    memcpy(path + dir_length + 1, name, name_length + 1);
    return path;
}

static bool face_has_family(const fontdb_face_t* face, const char* family)
{
    for(int i = 0; i < face->num_families; i++) {
        if(equals_ignoring_case(face->families[i], family)) {
            return true;
        }
    }

    return false;
}

static bool face_has_family_prefix(const fontdb_face_t* face, const char* prefix)
{
    size_t length = strlen(prefix);
    for(int i = 0; i < face->num_families; i++) {
        if(strncmp(face->families[i], prefix, length) == 0) {
            return true;
        }
    }

    return false;
}

static bool face_in_list(const fontdb_face_t* face, const char** families)
{
    for(int i = 0; families[i]; i++) {
        if(face_has_family(face, families[i])) {
            return true;
        }
    }

    return false;
}

static void fontdb_face_destroy(fontdb_face_t* face)
{
    for(int i = 0; i < face->num_families; i++)
        free(face->families[i]);
    free(face->families);
    free(face->full_name);
    free(face->postscript_name);
    free(face->filename);
    plutogfx_array_destroy(&face->ranges);
    if(face->font_face) {
        plutogfx_font_face_destroy(face->font_face);
    }

    free(face);
}

plutogfx_fontdb_t* plutogfx_fontdb_create(void)
{
    plutogfx_fontdb_t* db = calloc(1, sizeof(plutogfx_fontdb_t));
    plutogfx_array_init(&db->faces);
    plutogfx_array_init(&db->order);
    return db;
}

void plutogfx_fontdb_destroy(plutogfx_fontdb_t* db)
{
    if(db == NULL)
        return;
    for(int i = 0; i < db->faces.size; i++)
        fontdb_face_destroy(db->faces.data[i]);
    for(int i = 0; i < GENERIC_COUNT; i++)
        free(db->generics[i]);
    plutogfx_array_destroy(&db->faces);
    plutogfx_array_destroy(&db->order);
    free(db);
}

static char* get_name(hb_face_t* hb, hb_ot_name_id_t name_id, hb_language_t language)
{
    unsigned int length = hb_ot_name_get_utf8(hb, name_id, language, NULL, NULL);
    if(length == 0)
        return NULL;
    length += 1;
    char* name = malloc(length);
    hb_ot_name_get_utf8(hb, name_id, language, &length, name);
    return name;
}

static void add_family(fontdb_face_t* face, char* family)
{
    if(family == NULL)
        return;
    if(face_has_family(face, family)) {
        free(family);
        return;
    }

    face->families = realloc(face->families, (face->num_families + 1) * sizeof(char*));
    face->families[face->num_families++] = family;
}

static bool is_family_name_id(hb_ot_name_id_t name_id)
{
    return name_id == HB_OT_NAME_ID_TYPOGRAPHIC_FAMILY || name_id == HB_OT_NAME_ID_FONT_FAMILY;
}

static void collect_families(fontdb_face_t* face, hb_face_t* hb)
{
    char* primary = get_name(hb, HB_OT_NAME_ID_TYPOGRAPHIC_FAMILY, HB_LANGUAGE_INVALID);
    if(primary == NULL)
        primary = get_name(hb, HB_OT_NAME_ID_FONT_FAMILY, HB_LANGUAGE_INVALID);
    add_family(face, primary);

    unsigned int num_entries = 0;
    const hb_ot_name_entry_t* entries = hb_ot_name_list_names(hb, &num_entries);
    for(unsigned int i = 0; i < num_entries; i++) {
        if(is_family_name_id(entries[i].name_id)) {
            add_family(face, get_name(hb, entries[i].name_id, entries[i].language));
        }
    }
}

static void style_range(hb_face_t* hb, hb_font_t* font, hb_tag_t axis_tag,
    hb_style_tag_t style_tag, float* min, float* max)
{
    hb_ot_var_axis_info_t axis;
    if(hb_ot_var_find_axis_info(hb, axis_tag, &axis)) {
        *min = axis.min_value;
        *max = axis.max_value;
    } else {
        *min = hb_style_get_value(font, style_tag);
        *max = *min;
    }
}

static bool has_bold_name(hb_face_t* hb)
{
    char* style = get_name(hb, HB_OT_NAME_ID_FONT_SUBFAMILY, HB_LANGUAGE_INVALID);
    if(style == NULL)
        return false;
    bool bold = equals_ignoring_case(style, "Bold") || equals_ignoring_case(style, "Bold Italic");
    free(style);
    return bold;
}

static bool is_monospace(hb_font_t* font)
{
    hb_codepoint_t narrow, wide;
    if(!hb_font_get_nominal_glyph(font, 'i', &narrow))
        return false;
    if(!hb_font_get_nominal_glyph(font, 'M', &wide))
        return false;
    return hb_font_get_glyph_h_advance(font, narrow) == hb_font_get_glyph_h_advance(font, wide);
}

static void collect_style(fontdb_face_t* face, hb_face_t* hb)
{
    hb_font_t* font = hb_font_create(hb);
    style_range(hb, font, HB_OT_TAG_VAR_AXIS_WEIGHT, HB_STYLE_TAG_WEIGHT,
        &face->min_weight, &face->max_weight);
    if(face->max_weight == 400.f && has_bold_name(hb)) {
        face->min_weight = 700.f;
        face->max_weight = 700.f;
    }

    style_range(hb, font, HB_OT_TAG_VAR_AXIS_WIDTH, HB_STYLE_TAG_WIDTH,
        &face->min_width, &face->max_width);

    float min_slant, max_slant;
    style_range(hb, font, HB_OT_TAG_VAR_AXIS_SLANT, HB_STYLE_TAG_SLANT_ANGLE,
        &min_slant, &max_slant);
    face->min_slope = -max_slant;
    face->max_slope = -min_slant;

    float min_italic, max_italic;
    style_range(hb, font, HB_OT_TAG_VAR_AXIS_ITALIC, HB_STYLE_TAG_ITALIC,
        &min_italic, &max_italic);
    face->italic = max_italic > 0.f;
    face->monospace = is_monospace(font);
    hb_font_destroy(font);
}

static bool has_color_tables(hb_face_t* hb)
{
    return hb_ot_color_has_layers(hb) || hb_ot_color_has_paint(hb)
        || hb_ot_color_has_png(hb) || hb_ot_color_has_svg(hb);
}

static bool is_serif(const fontdb_face_t* face)
{
    const char* family = face->families[0];
    if(strstr(family, "Serif") && !strstr(family, "Sans"))
        return true;
    return face_in_list(face, serif_families);
}

static bool add_face(plutogfx_fontdb_t* db, hb_blob_t* blob, const char* filename, int index)
{
    hb_face_t* hb = hb_face_create(blob, index);
    if(hb_face_get_glyph_count(hb) == 0) {
        hb_face_destroy(hb);
        return false;
    }

    fontdb_face_t* face = calloc(1, sizeof(fontdb_face_t));
    face->filename = strdup(filename);
    face->index = index;
    face->full_name = get_name(hb, HB_OT_NAME_ID_FULL_NAME, HB_LANGUAGE_INVALID);
    face->postscript_name = get_name(hb, HB_OT_NAME_ID_POSTSCRIPT_NAME, HB_LANGUAGE_INVALID);
    face->has_color = has_color_tables(hb);
    collect_style(face, hb);
    collect_families(face, hb);
    hb_face_destroy(hb);

    if(face->num_families == 0) {
        fontdb_face_destroy(face);
        return false;
    }

    face->serif = is_serif(face);
    face->hidden = face->families[0][0] == '.';
    plutogfx_array_push(&db->faces, face);
    plutogfx_array_clear(&db->order);
    return true;
}

int plutogfx_fontdb_add_file(plutogfx_fontdb_t* db, const char* filename)
{
    hb_blob_t* blob = hb_blob_create_from_file_or_fail(filename);
    if(blob == NULL) {
        plutogfx_set_error_message("font error: failed to load file '%s'", filename);
        return 0;
    }

    int num_added = 0;
    unsigned int num_faces = hb_face_count(blob);
    for(unsigned int index = 0; index < num_faces; index++) {
        if(add_face(db, blob, filename, index)) {
            ++num_added;
        }
    }

    hb_blob_destroy(blob);
    return num_added;
}

static bool has_font_extension(const char* filename)
{
    const char* dot = strrchr(filename, '.');
    if(dot == NULL)
        return false;
    return equals_ignoring_case(dot, ".ttf")
        || equals_ignoring_case(dot, ".otf")
        || equals_ignoring_case(dot, ".ttc")
        || equals_ignoring_case(dot, ".otc");
}

static bool is_directory(const char* path);

static int add_dir_entry(plutogfx_fontdb_t* db, const char* dir, const char* name)
{
    if(name[0] == '.')
        return 0;
    int num_added = 0;
    char* path = join_path(dir, name);
    if(is_directory(path)) {
        num_added = plutogfx_fontdb_add_dir(db, path);
    } else if(has_font_extension(name)) {
        num_added = plutogfx_fontdb_add_file(db, path);
    }

    free(path);
    return num_added;
}

#ifdef _WIN32

#define MAX_PATH_LENGTH 1024

static bool is_directory(const char* path)
{
    wchar_t wpath[MAX_PATH_LENGTH];
    MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, sizeof(wpath) / sizeof(wchar_t));
    DWORD attributes = GetFileAttributesW(wpath);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

int plutogfx_fontdb_add_dir(plutogfx_fontdb_t* db, const char* dir)
{
    char* pattern = join_path(dir, "*");
    wchar_t wpattern[MAX_PATH_LENGTH];
    MultiByteToWideChar(CP_UTF8, 0, pattern, -1, wpattern, sizeof(wpattern) / sizeof(wchar_t));
    free(pattern);

    WIN32_FIND_DATAW data;
    HANDLE handle = FindFirstFileW(wpattern, &data);
    if(handle == INVALID_HANDLE_VALUE)
        return 0;
    int num_added = 0;
    do {
        char name[MAX_PATH_LENGTH];
        WideCharToMultiByte(CP_UTF8, 0, data.cFileName, -1, name, sizeof(name), NULL, NULL);
        num_added += add_dir_entry(db, dir, name);
    } while(FindNextFileW(handle, &data));
    FindClose(handle);
    return num_added;
}

#else

static bool is_directory(const char* path)
{
    struct stat st;
    if(stat(path, &st) != 0)
        return false;
    return S_ISDIR(st.st_mode);
}

int plutogfx_fontdb_add_dir(plutogfx_fontdb_t* db, const char* dir)
{
    struct dirent** entries = NULL;
    int num_entries = scandir(dir, &entries, NULL, alphasort);
    if(num_entries < 0)
        return 0;
    int num_added = 0;
    for(int i = 0; i < num_entries; i++) {
        num_added += add_dir_entry(db, dir, entries[i]->d_name);
        free(entries[i]);
    }

    free(entries);
    return num_added;
}

#endif

#ifdef __APPLE__

static int add_asset_dirs(plutogfx_fontdb_t* db, const char* dir)
{
    static const char prefix[] = "com_apple_MobileAsset_Font";
    struct dirent** entries = NULL;
    int num_entries = scandir(dir, &entries, NULL, alphasort);
    if(num_entries < 0)
        return 0;
    int num_added = 0;
    for(int i = 0; i < num_entries; i++) {
        if(strncmp(entries[i]->d_name, prefix, sizeof(prefix) - 1) == 0)
            num_added += add_dir_entry(db, dir, entries[i]->d_name);
        free(entries[i]);
    }

    free(entries);
    return num_added;
}

#define APPLE_RESERVED_FONTS \
    "/System/Library/PrivateFrameworks/FontServices.framework/Resources/Reserved"

#endif

static int add_env_dir(plutogfx_fontdb_t* db, const char* env, const char* subdir)
{
    const char* base = getenv(env);
    if(base == NULL || base[0] == '\0')
        return 0;
    char* path = join_path(base, subdir);
    int num_added = plutogfx_fontdb_add_dir(db, path);
    free(path);
    return num_added;
}

int plutogfx_fontdb_add_system_fonts(plutogfx_fontdb_t* db)
{
    int num_added = 0;
#if defined(_WIN32)
    num_added += add_env_dir(db, "WINDIR", "Fonts");
    num_added += add_env_dir(db, "LOCALAPPDATA", "Microsoft/Windows/Fonts");
#elif defined(__APPLE__)
    num_added += plutogfx_fontdb_add_dir(db, "/System/Library/Fonts");
    num_added += plutogfx_fontdb_add_dir(db, APPLE_RESERVED_FONTS);
    num_added += add_asset_dirs(db, "/System/Library/AssetsV2");
    num_added += add_asset_dirs(db, "/System/Library/Assets");
    num_added += plutogfx_fontdb_add_dir(db, "/Library/Fonts");
    num_added += add_env_dir(db, "HOME", "Library/Fonts");
#else
    num_added += plutogfx_fontdb_add_dir(db, "/usr/share/fonts");
    num_added += plutogfx_fontdb_add_dir(db, "/usr/local/share/fonts");
    num_added += add_env_dir(db, "HOME", ".fonts");
    num_added += add_env_dir(db, "HOME", ".local/share/fonts");
    num_added += add_env_dir(db, "XDG_DATA_HOME", "fonts");
#endif
    return num_added;
}

static generic_id_t generic_id(const char* family)
{
    if(family == NULL)
        return GENERIC_UNKNOWN;
    if(equals_ignoring_case(family, "sans-serif") || equals_ignoring_case(family, "sans"))
        return GENERIC_SANS_SERIF;
    if(equals_ignoring_case(family, "serif"))
        return GENERIC_SERIF;
    if(equals_ignoring_case(family, "monospace"))
        return GENERIC_MONOSPACE;
    if(equals_ignoring_case(family, "cursive"))
        return GENERIC_CURSIVE;
    if(equals_ignoring_case(family, "fantasy"))
        return GENERIC_FANTASY;
    if(equals_ignoring_case(family, "emoji"))
        return GENERIC_EMOJI;
    return GENERIC_UNKNOWN;
}

bool plutogfx_fontdb_set_generic_family(plutogfx_fontdb_t* db, const char* generic, const char* family)
{
    generic_id_t id = generic_id(generic);
    if(id == GENERIC_UNKNOWN)
        return false;
    free(db->generics[id]);
    db->generics[id] = family ? strdup(family) : NULL;
    plutogfx_array_clear(&db->order);
    return true;
}

static bool fontdb_has_family(plutogfx_fontdb_t* db, const char* family)
{
    for(int i = 0; i < db->faces.size; i++) {
        fontdb_face_t* face = db->faces.data[i];
        if(!face->hidden && face_has_family(face, family)) {
            return true;
        }
    }

    return false;
}

static const char* first_installed(plutogfx_fontdb_t* db, const char** families)
{
    for(int i = 0; families[i]; i++) {
        if(fontdb_has_family(db, families[i])) {
            return families[i];
        }
    }

    return NULL;
}

static const char* metric_equivalent(plutogfx_fontdb_t* db, const char* family)
{
    size_t count = sizeof(metric_equivalents) / sizeof(metric_equivalents[0]);
    for(size_t i = 0; i < count; i++) {
        if(in_list(metric_equivalents[i], family)) {
            return first_installed(db, metric_equivalents[i]);
        }
    }

    return NULL;
}

static const char* resolve_family(plutogfx_fontdb_t* db, const char* family)
{
    if(fontdb_has_family(db, family))
        return family;
    const char* equivalent = metric_equivalent(db, family);
    if(equivalent)
        return equivalent;
    generic_id_t id = generic_id(family);
    if(id == GENERIC_UNKNOWN)
        return NULL;
    const char* override = db->generics[id];
    if(override && fontdb_has_family(db, override))
        return override;
    return first_installed(db, default_generics[id]);
}

static float range_distance(float value, float min, float max)
{
    if(value < min)
        return min - value;
    if(value > max)
        return value - max;
    return 0.f;
}

static float width_distance(const fontdb_face_t* face, float width)
{
    return range_distance(width, face->min_width, face->max_width);
}

static float slope_distance(const fontdb_face_t* face, float slope)
{
    if(face->italic && slope > 0.f)
        return 0.f;
    return range_distance(slope, face->min_slope, face->max_slope);
}

static float weight_distance(const fontdb_face_t* face, float weight)
{
    if(weight < face->min_weight) {
        float distance = face->min_weight - weight;
        if(weight < 400.f)
            return distance + 1000.f;
        if(weight <= 500.f && face->min_weight > 500.f)
            return distance + 2000.f;
        return distance;
    }

    if(weight > face->max_weight) {
        float distance = weight - face->max_weight;
        if(weight < 400.f)
            return distance;
        return distance + 1000.f;
    }

    return 0.f;
}

static bool closer_style(const fontdb_face_t* a, const fontdb_face_t* b,
    const plutogfx_fontdb_request_t* request)
{
    float width_a = width_distance(a, request->width);
    float width_b = width_distance(b, request->width);
    if(width_a != width_b)
        return width_a < width_b;
    float slope_a = slope_distance(a, request->slope);
    float slope_b = slope_distance(b, request->slope);
    if(slope_a != slope_b)
        return slope_a < slope_b;
    return weight_distance(a, request->weight) <= weight_distance(b, request->weight);
}

static plutogfx_font_face_t* get_font_face(fontdb_face_t* face)
{
    if(face->font_face || face->broken)
        return face->font_face;
    face->font_face = plutogfx_font_face_create_from_file(face->filename, face->index);
    face->broken = face->font_face == NULL;
    return face->font_face;
}

static bool face_has_name(const fontdb_face_t* face, const char* name)
{
    if(face->full_name && equals_ignoring_case(face->full_name, name))
        return true;
    return face->postscript_name && equals_ignoring_case(face->postscript_name, name);
}

plutogfx_font_face_t* plutogfx_fontdb_match_local(plutogfx_fontdb_t* db, const char* name)
{
    if(name == NULL)
        return NULL;
    for(int i = 0; i < db->faces.size; i++) {
        fontdb_face_t* face = db->faces.data[i];
        if(face->hidden || !face_has_name(face, name))
            continue;
        plutogfx_font_face_t* font_face = get_font_face(face);
        if(font_face) {
            return font_face;
        }
    }

    return NULL;
}

plutogfx_font_face_t* plutogfx_fontdb_match_family(plutogfx_fontdb_t* db, const char* family,
    const plutogfx_fontdb_request_t* request)
{
    if(family == NULL)
        return NULL;
    family = resolve_family(db, family);
    if(family == NULL)
        return NULL;
    fontdb_face_t* best = NULL;
    for(int i = 0; i < db->faces.size; i++) {
        fontdb_face_t* face = db->faces.data[i];
        if(face->broken || face->hidden || !face_has_family(face, family))
            continue;
        if(best == NULL || closer_style(face, best, request)) {
            best = face;
        }
    }

    if(best == NULL)
        return NULL;
    return get_font_face(best);
}

static void load_ranges(fontdb_face_t* face)
{
    if(face->has_ranges)
        return;
    face->has_ranges = true;
    hb_blob_t* blob = hb_blob_create_from_file_or_fail(face->filename);
    if(blob == NULL)
        return;
    hb_face_t* hb = hb_face_create(blob, face->index);
    hb_set_t* unicodes = hb_set_create();
    hb_face_collect_unicodes(hb, unicodes);

    fontdb_range_t range = {HB_SET_VALUE_INVALID, HB_SET_VALUE_INVALID};
    while(hb_set_next_range(unicodes, &range.first, &range.last))
        plutogfx_array_push(&face->ranges, range);
    hb_set_destroy(unicodes);
    hb_face_destroy(hb);
    hb_blob_destroy(blob);
}

static bool face_has_codepoint(const fontdb_face_t* face, uint32_t codepoint)
{
    int lo = 0;
    int hi = face->ranges.size - 1;
    while(lo <= hi) {
        int mid = (lo + hi) / 2;
        const fontdb_range_t* range = &face->ranges.data[mid];
        if(codepoint < range->first) {
            hi = mid - 1;
        } else if(codepoint > range->last) {
            lo = mid + 1;
        } else {
            return true;
        }
    }

    return false;
}

static bool face_presents(const fontdb_face_t* face, plutogfx_glyph_presentation_t presentation)
{
    if(presentation == PLUTOGFX_GLYPH_PRESENTATION_EMOJI)
        return face->has_color;
    if(presentation == PLUTOGFX_GLYPH_PRESENTATION_TEXT)
        return !face->has_color;
    return true;
}

static bool face_covers(fontdb_face_t* face, const plutogfx_uint32_array_t* unicodes,
    plutogfx_glyph_presentation_t presentation)
{
    if(face->broken || !face_presents(face, presentation))
        return false;
    load_ranges(face);
    for(int i = 0; i < unicodes->size; i++) {
        if(!face_has_codepoint(face, unicodes->data[i])) {
            return false;
        }
    }

    return true;
}

static fontdb_face_t* closest_covering(plutogfx_fontdb_t* db, const char* family,
    const plutogfx_uint32_array_t* unicodes, plutogfx_glyph_presentation_t presentation,
    const plutogfx_fontdb_request_t* request)
{
    fontdb_face_t* best = NULL;
    for(int i = 0; i < db->faces.size; i++) {
        fontdb_face_t* face = db->faces.data[i];
        if(!face_has_family(face, family))
            continue;
        if(!face_covers(face, unicodes, presentation))
            continue;
        if(best == NULL || closer_style(face, best, request)) {
            best = face;
        }
    }

    return best;
}

static int preferred_index(const fontdb_face_t* face)
{
    for(int i = 0; preferred_families[i]; i++) {
        if(face_has_family(face, preferred_families[i])) {
            return i;
        }
    }

    return -1;
}

static rank_id_t fallback_rank(const fontdb_face_t* face, const char* sans_serif, const char* serif)
{
    if(face->hidden)
        return RANK_HIDDEN;
    if(sans_serif && face_has_family(face, sans_serif))
        return RANK_SANS_SERIF;
    if(serif && face_has_family(face, serif))
        return RANK_SERIF;
    if(face->priority >= 0)
        return RANK_PREFERRED;
    if(face_has_family_prefix(face, "Unifont") || face_has_family_prefix(face, "LastResort"))
        return RANK_LAST_RESORT;
    if(face->has_color)
        return RANK_COLOR;
    if(face_in_list(face, broad_families))
        return RANK_BROAD;
    if(face->monospace)
        return RANK_MONOSPACE;
    if(face_has_family_prefix(face, "Noto "))
        return RANK_NOTO;
    return RANK_OTHER;
}

static void push_fallback_faces(plutogfx_fontdb_t* db, rank_id_t rank, int priority)
{
    for(int i = 0; i < db->faces.size; i++) {
        fontdb_face_t* face = db->faces.data[i];
        if(face->rank == rank && face->priority == priority) {
            plutogfx_array_push(&db->order, face);
        }
    }
}

static void update_fallback_order(plutogfx_fontdb_t* db)
{
    if(db->order.size == db->faces.size)
        return;
    const char* sans_serif = resolve_family(db, "sans-serif");
    const char* serif = resolve_family(db, "serif");
    for(int i = 0; i < db->faces.size; i++) {
        fontdb_face_t* face = db->faces.data[i];
        face->priority = preferred_index(face);
        face->rank = fallback_rank(face, sans_serif, serif);
        if(face->rank != RANK_PREFERRED) {
            face->priority = 0;
        }
    }

    plutogfx_array_clear(&db->order);
    for(int rank = 0; rank < RANK_COUNT; rank++) {
        if(rank != RANK_PREFERRED) {
            push_fallback_faces(db, rank, 0);
            continue;
        }

        for(int i = 0; preferred_families[i]; i++) {
            push_fallback_faces(db, rank, i);
        }
    }
}

static bool face_fits(const fontdb_face_t* face, generic_id_t generic)
{
    if(generic == GENERIC_SERIF)
        return face->serif;
    if(generic == GENERIC_SANS_SERIF)
        return !face->serif && !face->monospace;
    if(generic == GENERIC_MONOSPACE)
        return face->monospace;
    return true;
}

static fontdb_face_t* match_fallback(plutogfx_fontdb_t* db, const plutogfx_uint32_array_t* unicodes,
    generic_id_t generic, plutogfx_glyph_presentation_t presentation,
    const plutogfx_fontdb_request_t* request)
{
    update_fallback_order(db);
    fontdb_face_t* best = NULL;
    for(int i = 0; i < db->order.size; i++) {
        fontdb_face_t* face = db->order.data[i];
        if(best && face->rank != best->rank)
            break;
        if(best && !face_fits(face, generic))
            continue;
        if(!face_covers(face, unicodes, presentation))
            continue;
        if(best == NULL)
            best = face;
        if(face_fits(face, generic)) {
            best = face;
            break;
        }
    }

    if(best == NULL)
        return NULL;
    return closest_covering(db, best->families[0], unicodes, presentation, request);
}

#define MAX_SUBTAG 8

static void read_subtag(const char** begin, const char* end, char subtag[MAX_SUBTAG + 1])
{
    const char* it = *begin;
    int length = 0;
    while(it < end && *it != '-' && *it != '_') {
        if(length < MAX_SUBTAG)
            subtag[length++] = plutogfx_to_lower(*it);
        ++it;
    }

    subtag[length] = '\0';
    if(it < end)
        ++it;
    *begin = it;
}

static bool is_traditional_subtag(const char* subtag)
{
    return strcmp(subtag, "hant") == 0
        || strcmp(subtag, "tw") == 0
        || strcmp(subtag, "mo") == 0;
}

static cjk_id_t parse_cjk_language(const char* language)
{
    if(language == NULL)
        return CJK_UNKNOWN;
    const char* it = language;
    const char* end = it + strlen(language);

    char subtag[MAX_SUBTAG + 1];
    read_subtag(&it, end, subtag);
    if(strcmp(subtag, "ja") == 0)
        return CJK_JAPANESE;
    if(strcmp(subtag, "ko") == 0)
        return CJK_KOREAN;
    if(strcmp(subtag, "zh") != 0) {
        return CJK_UNKNOWN;
    }

    cjk_id_t id = CJK_SIMPLIFIED;
    while(it < end) {
        read_subtag(&it, end, subtag);
        if(strcmp(subtag, "hans") == 0)
            return CJK_SIMPLIFIED;
        if(strcmp(subtag, "hk") == 0)
            return CJK_HONG_KONG;
        if(is_traditional_subtag(subtag)) {
            id = CJK_TRADITIONAL;
        }
    }

    return id;
}

static bool is_cjk_punctuation(plutogfx_codepoint_t codepoint)
{
    return (codepoint >= 0x3000 && codepoint <= 0x303F)
        || (codepoint >= 0xFF00 && codepoint <= 0xFFEF);
}

static bool cjk_writes(cjk_id_t id, plutogfx_codepoint_t codepoint)
{
    if(is_cjk_punctuation(codepoint))
        return true;
    hb_script_t script = hb_unicode_script(hb_unicode_funcs_get_default(), codepoint);
    if(script == HB_SCRIPT_HAN)
        return true;
    if(id == CJK_JAPANESE)
        return script == HB_SCRIPT_HIRAGANA || script == HB_SCRIPT_KATAKANA;
    if(id == CJK_KOREAN)
        return script == HB_SCRIPT_HANGUL;
    return script == HB_SCRIPT_BOPOMOFO;
}

static fontdb_face_t* match_families(plutogfx_fontdb_t* db, const char** families,
    const plutogfx_uint32_array_t* unicodes, plutogfx_glyph_presentation_t presentation,
    const plutogfx_fontdb_request_t* request)
{
    for(int i = 0; families[i]; i++) {
        fontdb_face_t* face = closest_covering(db, families[i], unicodes, presentation, request);
        if(face) {
            return face;
        }
    }

    return NULL;
}

static fontdb_face_t* match_language(plutogfx_fontdb_t* db, const plutogfx_uint32_array_t* unicodes,
    const char* language, generic_id_t generic, plutogfx_glyph_presentation_t presentation,
    const plutogfx_fontdb_request_t* request)
{
    cjk_id_t id = parse_cjk_language(language);
    if(id == CJK_UNKNOWN || !cjk_writes(id, unicodes->data[0]))
        return NULL;
    fontdb_face_t* face = NULL;
    if(generic == GENERIC_SERIF)
        face = match_families(db, cjk_serif_families[id], unicodes, presentation, request);
    if(generic == GENERIC_MONOSPACE)
        face = match_families(db, cjk_mono_families[id], unicodes, presentation, request);
    if(face == NULL)
        face = match_families(db, cjk_sans_families[id], unicodes, presentation, request);
    return face;
}

static bool is_default_ignorable(plutogfx_codepoint_t codepoint)
{
    static const plutogfx_codepoint_t ranges[][2] = {
        {0x00AD, 0x00AD},
        {0x034F, 0x034F},
        {0x061C, 0x061C},
        {0x115F, 0x1160},
        {0x17B4, 0x17B5},
        {0x180B, 0x180F},
        {0x200B, 0x200F},
        {0x202A, 0x202E},
        {0x2060, 0x206F},
        {0x3164, 0x3164},
        {0xFE00, 0xFE0F},
        {0xFEFF, 0xFEFF},
        {0xFFA0, 0xFFA0},
        {0xFFF0, 0xFFF8},
        {0x1BCA0, 0x1BCA3},
        {0x1D173, 0x1D17A},
        {0xE0000, 0xE0FFF}
    };

    for(size_t i = 0; i < sizeof(ranges) / sizeof(ranges[0]); i++) {
        if(codepoint >= ranges[i][0] && codepoint <= ranges[i][1]) {
            return true;
        }
    }

    return false;
}

static bool is_private_use(plutogfx_codepoint_t codepoint)
{
    return (codepoint >= 0xE000 && codepoint <= 0xF8FF) || codepoint >= 0xF0000;
}

static void collect_text(plutogfx_uint32_array_t* unicodes, const uint16_t* text, int length)
{
    plutogfx_text_iterator_t it;
    plutogfx_text_iterator_init(&it, text, length, PLUTOGFX_TEXT_ENCODING_UTF16);
    while(plutogfx_text_iterator_has_next(&it)) {
        plutogfx_codepoint_t codepoint = plutogfx_text_iterator_next(&it);
        if(!is_default_ignorable(codepoint) && !is_private_use(codepoint)) {
            plutogfx_array_push(unicodes, codepoint);
        }
    }
}

plutogfx_font_face_t* plutogfx_fontdb_match_text(plutogfx_fontdb_t* db, const uint16_t* text, int length,
    const char* generic, const char* language, plutogfx_glyph_presentation_t presentation,
    const plutogfx_fontdb_request_t* request)
{
    if(length <= 0)
        return NULL;
    generic_id_t id = generic_id(generic);
    plutogfx_uint32_array_t unicodes;
    plutogfx_array_init(&unicodes);
    collect_text(&unicodes, text, length);

    fontdb_face_t* face = NULL;
    if(unicodes.size > 0) {
        face = match_language(db, &unicodes, language, id, presentation, request);
        if(face == NULL) {
            face = match_fallback(db, &unicodes, id, presentation, request);
        }
    }

    plutogfx_array_destroy(&unicodes);
    if(face == NULL)
        return NULL;
    return get_font_face(face);
}
