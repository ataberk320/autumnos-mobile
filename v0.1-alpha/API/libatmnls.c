#include <stdint.h>
#include <hb.h>
#include <hb-ft.h>
#include <stdlib.h>
#include "../include/SymbolTable/table.h"

void AutumnAPI_ShapeCompx(hb_font_t *hb_font, const char *txt);

uint32_t AutumnAPI_UnicodeTF8(const char** s, hb_font_t *hb_font) {
	if (!s || !*s) return 0;
	const unsigned char* p = (const unsigned char*)*s;
	if (!*p) return 0;
	
	if (p[0] >= 0xF0 && hb_font) { 
	    AutumnAPI_ShapeCompx(hb_font, *s);
	}

	if (p[0] < 0x80) {
		*s += 1;
		return p[0];
	}
	else if ((p[0] & 0xE0) == 0xC0) {
		if (p[1] == 0) { *s += 1; return 0xFFFD; }
		*s += 2;
		return ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
	}
	else if ((p[0] & 0xF0) == 0xE0) {
		if (p[1] == 0 || p[2] == 0) { *s += 1; return 0xFFFD; }
        	*s += 3;
		return ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
    	}
	else if ((p[0] & 0xF8) == 0xF0) {
        	if (p[1] == 0 || p[2] == 0 || p[3] == 0) { *s += 1; return 0xFFFD; }
        	*s += 4;
        	return ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
    	}
	*s += 1;
	return 0xFFFD;
}

void AutumnAPI_ShapeCompx(hb_font_t *hb_font, const char *txt) {
	if (!hb_font || !txt) return;
	hb_buffer_t *buf = hb_buffer_create();
	if (!buf) return;
	hb_buffer_add_utf8(buf, txt, -1, 0, -1);
	hb_buffer_guess_segment_properties(buf);
	
	hb_shape(hb_font, buf, NULL, 0);

	hb_buffer_destroy(buf);
}

#ifndef AUTUMN_NLS_NO_API_INIT
void api_init(SYM_TAB* target_symb) {
    static NATIVELS_API nls_api = {
        .ConvertToUTF = AutumnAPI_UnicodeTF8,
        .HarfbuzzShape = AutumnAPI_ShapeCompx
    };

    if (target_symb) {
        target_symb->nls = &nls_api;
    }
}
#endif

