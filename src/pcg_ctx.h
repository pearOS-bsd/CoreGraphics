/* The context object, shared by the bitmap context and the PDF context.  BSD-2-Clause. */
#ifndef PCG_CTX_H
#define PCG_CTX_H
#include "pcg_cs.h"

enum { CS_RGB = 1, CS_GRAY = 2 };

struct cmask { int ref; uint8_t m[]; }; /* path clip: 8-bit coverage per device pixel, shared between saved states */
struct gstate {
    struct cmask *mask;
    pcg_affine ctm;
    pcg_float fill[4]; /* r g b a, or gray in [0] */
    pcg_float alpha;
    pcg_rect clip;    /* device space, pixels, y down */
    pcg_rect box;     /* bounding box of the clip, device space; CGRectNull when empty (what GetClipBoundingBox reports) */
    int blend; int iq;
    bool shadow; pcg_size soff; pcg_float sblur, scolor[4]; /* offset and blur are in base space; colour straight r g b a */
    bool noaa, noaa_allowed; /* SetShouldAntialias(false), SetAllowsAntialiasing(false) */
    pcg_float flatness;
    signed char fsp, ssp; /* fill/stroke colour space as set: 0 initial (DeviceGray), 1 gray, 2 rgb */
    bool isgray; pcg_float gray; /* fill colour was set in the gray space */
    pcg_float stroke[4]; bool sisgray; pcg_float sgray;
    pcg_float dash[16]; int ndash; pcg_float dphase; /* user space */
    pcg_float lw, miter; int cap, join; /* line width (user space), miter limit, cap 0 butt 1 round 2 square, join 0 miter 1 round 2 bevel */
    pcg_pattern_ref fpat, spat; pcg_float fpc[4], spc[4]; bool fpgray, spgray; /* the fill and stroke patterns, and the colour of a stencil */
    pcg_size phase;
    pcg_colorspace_ref fcs, scs; /* set while the fill or stroke space is a pattern space */
    struct pcg_font *font; pcg_float fsize, cspace; int tmode; /* text state saved with the rest; the text matrix is not */
    bool nosmooth, smooth_denied, noquant, quant_denied; /* SetShouldSmoothFonts, SetAllowsFontSmoothing, ...Quantize... */
    bool stencil; /* inside the cell of a stencil pattern: colour calls are ignored */
    struct gstate *next;
};
struct pcg_context {
    PCG_OBJ_HEAD
    void *data; bool own;
    size_t w, h, bpr, bpp;
    int model;                 /* CS_* of the destination */
    int off_a, off_r, off_g, off_b; /* byte offsets; -1 = none */
    bool premul;
    bool as_path;              /* set while a list of rectangles is filled */
    pcg_colorspace_ref cs; pcg_bitmap_info info;
    struct gstate *gs;
    pcg_path_ref path; /* current path, in device space */
    struct tlayer *tl;         /* open transparency layers */
    pcg_float bsx, bsy;        /* scale of the base transform (a layer of a scaled context): GetCTM leaves it out */
    void (*data_release)(void *info, void *data); void *data_info;
    struct pdfw *pdf;          /* a PDF context records the drawing instead of painting it */
    int tiling;                /* pattern cells being drawn */
    pcg_affine tm; bool tmset; /* the text matrix, identity until set */
    float edr; bool has_edr;   /* CGContextSetEDRTargetHeadroom */
};

void pcg_ctx_class(void);
/* what text drawing (CGText.c) takes from the context (CGBitmapContext.c) */
void pcg_ctx_fill(struct pcg_context *c, pcg_path_ref path);
void pcg_ctx_stroke(struct pcg_context *c, pcg_path_ref path);
void pcg_ctx_clip(struct pcg_context *c, pcg_path_ref path);
/* the patterns a graphics state holds (CGBitmapContext.c) */
void pcg_pattern_release_state(struct gstate *g);
void pcg_pattern_tile(struct pcg_context *c, const struct pcg_pattern *p, const pcg_float *comp, bool gray);
/* a PDF context: what each drawing call records (CGPDFContext.c) */
void pdfw_save(struct pcg_context *c);
void pdfw_restore(struct pcg_context *c);
/* the current path (device space = page space): fill 0 none, 1 non-zero, 2 even-odd */
void pdfw_paint(struct pcg_context *c, pcg_path_ref path, int fill, bool stroke);
void pdfw_clip(struct pcg_context *c, pcg_path_ref path, bool evenodd);
void pdfw_image(struct pcg_context *c, pcg_rect r, pcg_image_ref im);
void pdfw_gradient(struct pcg_context *c, pcg_gradient_ref g, pcg_point p0, pcg_float r0, pcg_point p1, pcg_float r1, bool radial, unsigned options);
void pdfw_free(struct pcg_context *c);
/* the 16 x 16 threshold matrix of gradient dithering (CGBitmapContext.c) */
extern const unsigned short pcg_dither16[16][16];

#endif
