#include "plutogfx.h"

#include <assert.h>

int plutogfx_codepoint_to_utf16(plutogfx_codepoint_t codepoint, uint16_t utf16[2])
{
    int extra = (codepoint > 0xFFFF);
    if(utf16) {
        if(extra) {
            utf16[0] = (uint16_t)((0xD800 - 64) + (codepoint >> 10));
            utf16[1] = (uint16_t)(0xDC00 | (codepoint & 0x3FF));
        } else {
            utf16[0] = (uint16_t)(codepoint);
        }
    }

    return 1 + extra;
}

int plutogfx_codepoint_to_utf8(plutogfx_codepoint_t codepoint, uint8_t utf8[4])
{
    if(codepoint <= 0x7F) {
        if(utf8) {
            utf8[0] = (uint8_t)(codepoint);
        }

        return 1;
    }

    if(codepoint <= 0x7FF) {
        if(utf8) {
            utf8[0] = (uint8_t)(0xC0 | (codepoint >> 6));
            utf8[1] = (uint8_t)(0x80 | (codepoint & 0x3F));
        }

        return 2;
    }

    if(codepoint <= 0xFFFF) {
        if(utf8) {
            utf8[0] = (uint8_t)(0xE0 | (codepoint >> 12));
            utf8[1] = (uint8_t)(0x80 | ((codepoint >> 6) & 0x3F));
            utf8[2] = (uint8_t)(0x80 | (codepoint & 0x3F));
        }

        return 3;
    }

    if(utf8) {
        utf8[0] = (uint8_t)(0xF0 | (codepoint >> 18));
        utf8[1] = (uint8_t)(0x80 | ((codepoint >> 12) & 0x3F));
        utf8[2] = (uint8_t)(0x80 | ((codepoint >> 6) & 0x3F));
        utf8[3] = (uint8_t)(0x80 | (codepoint & 0x3F));
    }

    return 4;
}

static int plutogfx_text_iterator_length(const void* data, plutogfx_text_encoding_t encoding)
{
    int length = 0;
    switch(encoding) {
    case PLUTOGFX_TEXT_ENCODING_LATIN1:
    case PLUTOGFX_TEXT_ENCODING_UTF8: {
        const uint8_t* text = data;
        while(*text++)
            length++;
        break;
    } case PLUTOGFX_TEXT_ENCODING_UTF16: {
        const uint16_t* text = data;
        while(*text++)
            length++;
        break;
    } case PLUTOGFX_TEXT_ENCODING_UTF32: {
        const uint32_t* text = data;
        while(*text++)
            length++;
        break;
    } default:
        assert(false);
    }

    return length;
}

void plutogfx_text_iterator_init(plutogfx_text_iterator_t* it,
    const void* text, int length, plutogfx_text_encoding_t encoding)
{
    if(length == -1)
        length = plutogfx_text_iterator_length(text, encoding);
    it->text = text;
    it->length = length;
    it->encoding = encoding;
    it->index = 0;
}

bool plutogfx_text_iterator_has_next(const plutogfx_text_iterator_t* it)
{
    return it->index < it->length;
}

plutogfx_codepoint_t plutogfx_text_iterator_next(plutogfx_text_iterator_t* it)
{
    plutogfx_codepoint_t codepoint = 0;
    switch(it->encoding) {
    case PLUTOGFX_TEXT_ENCODING_LATIN1: {
        const uint8_t* text = it->text;
        codepoint = text[it->index++];
        break;
    } case PLUTOGFX_TEXT_ENCODING_UTF8: {
        static const uint8_t trailing[256] = {
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
            1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
            2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5
        };

        static const uint32_t offsets[6] = {
            0x00000000, 0x00003080, 0x000E2080, 0x03C82080, 0xFA082080, 0x82082080
        };

        const uint8_t* text = it->text;
        codepoint = text[it->index++];

        int trailing_count = trailing[codepoint];
        if(trailing_count > it->length - it->index) {
            break;
        }

        uint32_t offset_value = offsets[trailing_count];
        while(trailing_count-- > 0)
            codepoint = (codepoint << 6) + text[it->index++];
        codepoint -= offset_value;
        break;
    } case PLUTOGFX_TEXT_ENCODING_UTF16: {
        const uint16_t* text = it->text;
        codepoint = text[it->index++];
        if((codepoint & 0xFC00) == 0xD800 && it->index < it->length) {
            uint16_t trail = text[it->index];
            if((trail & 0xFC00) == 0xDC00) {
                codepoint = (codepoint << 10) + trail - ((0xD800u << 10) - 0x10000u + 0xDC00u);
                it->index++;
            }
        }

        break;
    } case PLUTOGFX_TEXT_ENCODING_UTF32: {
        const uint32_t* text = it->text;
        codepoint = text[it->index++];
        break;
    } default:
        assert(false);
    }

    return codepoint;
}
