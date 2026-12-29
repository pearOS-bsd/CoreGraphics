/* CGFunction and CGDataConsumer: callback objects.  BSD-2-Clause.  A CGFunction is only ever used through shadings and
 * patterns (no public evaluate call), a CGDataConsumer through PDF contexts and image destinations: here they are the
 * objects with their lifecycle (the release callback runs when the last reference goes). */
#include "pcg_obj.h"

struct pcg_function { PCG_OBJ_HEAD void *info; size_t din, dout; pcg_float *domain, *range; pcg_function_callbacks cb; };
struct pcg_data_consumer { PCG_OBJ_HEAD void *info; pcg_data_consumer_callbacks cb; };

static void fn_fin(void *o) { struct pcg_function *f = o; if (f->cb.releaseInfo) f->cb.releaseInfo(f->info); free(f->domain); free(f->range); }
static void dc_fin(void *o) { struct pcg_data_consumer *c = o; if (c->cb.releaseConsumer) c->cb.releaseConsumer(c->info); }
static void fn_init(void) { pcg_obj_class(PCG_CLS_FUNCTION, "CGFunction", fn_fin, NULL); }
static void dc_init(void) { pcg_obj_class(PCG_CLS_CONSUMER, "CGDataConsumer", dc_fin, NULL); }

PCG_EXPORT unsigned long PCG(CGFunctionGetTypeID)(void) { PCG_CALL(); fn_init(); return pcg_obj_typeid(PCG_CLS_FUNCTION); }
PCG_EXPORT pcg_function_ref PCG(CGFunctionCreate)(void *info, size_t din, const pcg_float *domain, size_t dout, const pcg_float *range, const pcg_function_callbacks *cb) {
    PCG_CALL();
    if (!cb || !cb->evaluate || din == 0 || dout == 0) return NULL; /* Apple: any version, range may be NULL */
    fn_init();
    struct pcg_function *f = pcg_obj_new(PCG_CLS_FUNCTION, sizeof *f);
    if (!f) return NULL;
    f->info = info; f->din = din; f->dout = dout; f->cb = *cb;
    { f->domain = malloc(din * 2 * sizeof(pcg_float)); if (domain) memcpy(f->domain, domain, din * 2 * sizeof(pcg_float)); else for (size_t i = 0; i < din * 2; i++) f->domain[i] = i & 1 ? 1e300 : -1e300; }
    if (range) { f->range = malloc(dout * 2 * sizeof(pcg_float)); memcpy(f->range, range, dout * 2 * sizeof(pcg_float)); }
    return f;
}
PCG_EXPORT pcg_function_ref PCG(CGFunctionRetain)(pcg_function_ref f) { PCG_CALL(); return pcg_obj_retain(f); }
PCG_EXPORT void PCG(CGFunctionRelease)(pcg_function_ref f) { PCG_CALL(); pcg_obj_release(f); }

PCG_EXPORT unsigned long PCG(CGDataConsumerGetTypeID)(void) { PCG_CALL(); dc_init(); return pcg_obj_typeid(PCG_CLS_CONSUMER); }
PCG_EXPORT pcg_data_consumer_ref PCG(CGDataConsumerCreate)(void *info, const pcg_data_consumer_callbacks *cb) {
    PCG_CALL();
    if (!cb) return NULL; /* Apple accepts callbacks without putBytes */
    dc_init();
    struct pcg_data_consumer *c = pcg_obj_new(PCG_CLS_CONSUMER, sizeof *c);
    if (!c) return NULL;
    c->info = info; c->cb = *cb;
    return c;
}
PCG_EXPORT pcg_data_consumer_ref PCG(CGDataConsumerRetain)(pcg_data_consumer_ref c) { PCG_CALL(); return pcg_obj_retain(c); }
PCG_EXPORT void PCG(CGDataConsumerRelease)(pcg_data_consumer_ref c) { PCG_CALL(); pcg_obj_release(c); }
