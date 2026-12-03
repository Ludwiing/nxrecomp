// Movie and font descriptors may reuse an index without sharing storage.
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include "nvn_api.h"
#include "platform/platform.h"

static tex_t textures[512];
static view_t views[512];
static samp_par samplers[512];
static unsigned writes;
static void texture(int id, const tex_t *t, const view_t *v) {
    textures[id] = *t;
    views[id] = v ? *v : (view_t){0};
    writes++;
}
static void sampler(int id, const samp_par *s) { samplers[id] = *s; }
const GfxBackend *gfx_backend(void) {
    static const GfxBackend b = {.texture_register = texture, .sampler_register = sampler};
    return &b;
}
void plat_mutex_lock(PlatMutex *m) { (void)m; }
void plat_mutex_unlock(PlatMutex *m) { (void)m; }
void rt_fatal(const char *fmt, ...) { (void)fmt; abort(); }

int main(void) {
    dpool_t font = {.n = 512}, movie = {.n = 512};
    dpool_t sf = {.n = 512}, sm = {.n = 512};
    nvn_dpool_init(&font, 0); nvn_dpool_init(&movie, 0);
    nvn_dpool_init(&sf, 1); nvn_dpool_init(&sm, 1);
    tex_t atlas = {.mem = (void *)0x1000}, video = {.mem = (void *)0x2000};
    view_t layer = {.set_layers = 1, .min_layer = 3, .nlayers = 1};
    samp_par nearest = {.minf = 0}, linear = {.minf = 1};
    nvn_dpool_texture(&font, 257, &atlas, &layer);
    nvn_dpool_texture(&font, 258, &atlas, NULL);
    nvn_dpool_sampler(&sf, 257, &nearest);
    nvn_dpool_bind(&font, 0); nvn_dpool_bind(&sf, 1);
    nvn_dpool_texture(&movie, 257, &video, NULL);
    nvn_dpool_sampler(&sm, 257, &linear);
    assert(textures[257].mem == atlas.mem && views[257].min_layer == 3);
    assert(samplers[257].minf == 0);
    unsigned before = writes;
    nvn_dpool_bind(&font, 0);
    assert(writes == before);
    nvn_dpool_bind(&movie, 0); nvn_dpool_bind(&sm, 1);
    assert(textures[257].mem == video.mem && !views[257].set_layers);
    assert(textures[258].mem == NULL && samplers[257].minf == 1);
    video.mem = (void *)0x3000;
    nvn_dpool_texture(&movie, 257, &video, NULL);
    assert(textures[257].mem == video.mem);
    nvn_dpool_bind(&font, 0);
    assert(textures[257].mem == atlas.mem && views[257].min_layer == 3);
    nvn_dpool_finalize(&movie);
    assert(textures[257].mem == atlas.mem);
    nvn_dpool_finalize(&font);
    assert(textures[257].mem == NULL && textures[258].mem == NULL);
    nvn_dpool_finalize(&sm); nvn_dpool_finalize(&sf);
    nvn_dpool_bind(NULL, 0); nvn_dpool_bind(NULL, 1);
    puts("descriptor pool isolation: OK");
}
