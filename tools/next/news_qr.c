/* Same QR encoder as phone transfers, compiled only for the local preview. */
#include "qrcodegen.h"

static char text[513];
static unsigned char tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(20)];
static unsigned char bits[sizeof tmp];

char *input(void) { return text; }

int encode(int len)
{
    if (len <= 0 || len > 512) return 0;
    text[len] = '\0';
    if (!qrcodegen_encodeText(text, tmp, bits, qrcodegen_Ecc_MEDIUM, 1, 20,
                             qrcodegen_Mask_AUTO, true)) return 0;
    return qrcodegen_getSize(bits);
}

int pixel(int x, int y) { return qrcodegen_getModule(bits, x, y); }
