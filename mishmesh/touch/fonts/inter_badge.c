/*******************************************************************************
 * Size: 10 px
 * Bpp: 4
 * Opts: --bpp 4 --size 10 --no-compress --format lvgl --font Inter-SemiBold.ttf -r 0x20,0x2E,0x30-0x3A --lv-font-name inter_badge -o inter_badge.c
 ******************************************************************************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
#include "lvgl.h"
#else
#include "lvgl/lvgl.h"
#endif

#ifndef INTER_BADGE
#define INTER_BADGE 1
#endif

#if INTER_BADGE

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0020 " " */

    /* U+002E "." */
    0x9, 0x11, 0xe3,

    /* U+0030 "0" */
    0x4, 0xdf, 0xa0, 0x0, 0xe9, 0x4e, 0x80, 0x5f,
    0x0, 0x6e, 0x7, 0xd0, 0x4, 0xf0, 0x7d, 0x0,
    0x4f, 0x5, 0xf0, 0x6, 0xe0, 0xe, 0x94, 0xe8,
    0x0, 0x4d, 0xfa, 0x0,

    /* U+0031 "1" */
    0x8, 0xf8, 0x8c, 0xd8, 0x30, 0xc8, 0x0, 0xc8,
    0x0, 0xc8, 0x0, 0xc8, 0x0, 0xc8, 0x0, 0xc8,

    /* U+0032 "2" */
    0x7, 0xef, 0x90, 0x3f, 0x54, 0xf5, 0x26, 0x0,
    0xc7, 0x0, 0x3, 0xf2, 0x0, 0x2e, 0x80, 0x1,
    0xd9, 0x0, 0x1d, 0xd3, 0x32, 0x5f, 0xff, 0xfa,

    /* U+0033 "3" */
    0x6, 0xef, 0xa0, 0x3f, 0x63, 0xe7, 0x0, 0x0,
    0xd7, 0x0, 0x9f, 0xc0, 0x0, 0x13, 0xd8, 0x25,
    0x0, 0x8d, 0x4f, 0x64, 0xda, 0x6, 0xef, 0xa1,

    /* U+0034 "4" */
    0x0, 0xb, 0xf3, 0x0, 0x4, 0xef, 0x30, 0x0,
    0xe5, 0xf3, 0x0, 0x8c, 0xf, 0x30, 0x2f, 0x20,
    0xf3, 0x7, 0xff, 0xff, 0xf2, 0x12, 0x22, 0xf5,
    0x0, 0x0, 0xf, 0x30,

    /* U+0035 "5" */
    0xf, 0xff, 0xf3, 0x1f, 0x33, 0x30, 0x2f, 0x0,
    0x0, 0x4f, 0xbe, 0x80, 0x28, 0x44, 0xf6, 0x1,
    0x0, 0xb9, 0x5f, 0x44, 0xf6, 0x7, 0xee, 0x80,

    /* U+0036 "6" */
    0x3, 0xcf, 0xa0, 0xe, 0xa4, 0xe8, 0x4f, 0x0,
    0x34, 0x7d, 0x8e, 0xb1, 0x7f, 0x73, 0xca, 0x6f,
    0x0, 0x7d, 0x1f, 0x73, 0xda, 0x4, 0xdf, 0xb1,

    /* U+0037 "7" */
    0x9f, 0xff, 0xf5, 0x23, 0x35, 0xf3, 0x0, 0x9,
    0xc0, 0x0, 0x1f, 0x50, 0x0, 0x7d, 0x0, 0x0,
    0xe6, 0x0, 0x6, 0xe0, 0x0, 0xd, 0x70, 0x0,

    /* U+0038 "8" */
    0x6, 0xde, 0xa0, 0x2f, 0x62, 0xd8, 0x1f, 0x30,
    0xc7, 0x7, 0xff, 0xc0, 0x2f, 0x63, 0xd8, 0x7e,
    0x0, 0x7d, 0x4f, 0x52, 0xcb, 0x7, 0xef, 0xb1,

    /* U+0039 "9" */
    0x6, 0xee, 0x80, 0x3f, 0x64, 0xe7, 0x7d, 0x0,
    0x9c, 0x5f, 0x21, 0xdd, 0xa, 0xfe, 0xad, 0x14,
    0x10, 0x9a, 0x2f, 0x65, 0xf5, 0x6, 0xee, 0x70,

    /* U+003A ":" */
    0x9, 0x11, 0xe3, 0x0, 0x0, 0x0, 0x9, 0x11,
    0xe3
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 40, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 0, .adv_w = 51, .box_w = 3, .box_h = 2, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 3, .adv_w = 106, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 31, .adv_w = 68, .box_w = 4, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 47, .adv_w = 100, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 71, .adv_w = 102, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 95, .adv_w = 107, .box_w = 7, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 123, .adv_w = 98, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 147, .adv_w = 102, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 171, .adv_w = 92, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 195, .adv_w = 102, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 219, .adv_w = 102, .box_w = 6, .box_h = 8, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 243, .adv_w = 51, .box_w = 3, .box_h = 6, .ofs_x = 0, .ofs_y = 0}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const uint16_t unicode_list_0[] = {
    0x0, 0xe
};

/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 32, .range_length = 15, .glyph_id_start = 1,
        .unicode_list = unicode_list_0, .glyph_id_ofs_list = NULL, .list_length = 2, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    },
    {
        .range_start = 48, .range_length = 11, .glyph_id_start = 3,
        .unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY
    }
};

/*-----------------
 *    KERNING
 *----------------*/


/*Pair left and right glyphs for kerning*/
static const uint8_t kern_pair_glyph_ids[] =
{
    2, 1,
    2, 3,
    2, 4,
    2, 6,
    2, 8,
    2, 9,
    2, 10,
    2, 11,
    2, 12,
    3, 2,
    3, 10,
    5, 7,
    6, 2,
    7, 2,
    7, 4,
    8, 2,
    9, 2,
    10, 2,
    10, 3,
    10, 6,
    10, 7,
    10, 8,
    10, 9,
    10, 10,
    10, 11,
    10, 12,
    10, 13,
    11, 2,
    12, 2,
    12, 10
};

/* Kerning between the respective left and right glyphs
 * 4.4 format which needs to scaled with `kern_scale`*/
static const int8_t kern_pair_values[] =
{
    -3, -4, -14, -4, -1, -4, -3, -4,
    -2, -4, -3, -2, -3, -5, -5, -4,
    -5, -20, -2, -3, -9, -2, -2, 3,
    -2, -2, -5, -3, -4, -3
};

/*Collect the kern pair's data in one place*/
static const lv_font_fmt_txt_kern_pair_t kern_pairs =
{
    .glyph_ids = kern_pair_glyph_ids,
    .values = kern_pair_values,
    .pair_cnt = 30,
    .glyph_ids_size = 0
};

/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LVGL_VERSION_MAJOR == 8
/*Store all the custom data of the font*/
static  lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = &kern_pairs,
    .kern_scale = 16,
    .cmap_num = 2,
    .bpp = 4,
    .kern_classes = 0,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};



/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t inter_badge = {
#else
lv_font_t inter_badge = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 8,          /*The maximum line height required by the font*/
    .base_line = 0,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -2,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};



#endif /*#if INTER_BADGE*/

