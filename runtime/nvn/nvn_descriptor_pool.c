// Descriptor indices are local to a pool; a movie and a font atlas may both use slot 257.
#include "nvn_api.h"
#include "nvn_hmap.h"
#include "platform/platform.h"

typedef struct {
    tex_t texture;
    view_t view;
    samp_par sampler;
    int has_view;
} Descriptor;

typedef struct NvnDescriptors {
    nvn_hmap entries;
    int sampler;
} NvnDescriptors;

static PlatMutex lock = PLAT_MUTEX_INIT;
static NvnDescriptors *active[2];

static void publish(int id, const Descriptor *d, int sampler) {
    if (sampler) gfx_backend()->sampler_register(id, &d->sampler);
    else gfx_backend()->texture_register(id, &d->texture, d->has_view ? &d->view : NULL);
}

static void publish_pool(NvnDescriptors *p, int clear) {
    if (!p) return;
    const Descriptor empty = {0};
    for (uint32_t k = 0; k < p->entries.cap; k++) {
        if (!p->entries.vals[k]) continue;
        int id;
        memcpy(&id, p->entries.keys + k * sizeof id, sizeof id);
        publish(id, clear ? &empty : p->entries.vals[k], p->sampler);
    }
}

void nvn_dpool_init(dpool_t *p, int sampler) {
    if (p->n < 0 || p->n > (1 << 20)) rt_fatal("nvn: invalid descriptor pool size %d", p->n);
    p->descriptors = calloc(1, sizeof *p->descriptors);
    if (!p->descriptors) rt_fatal("nvn: allocating descriptor pool");
    nvn_hm_init(&p->descriptors->entries, sizeof(int));
    p->descriptors->sampler = sampler;
}

void nvn_dpool_finalize(dpool_t *p) {
    plat_mutex_lock(&lock);
    NvnDescriptors *d = p->descriptors;
    if (d) {
        if (active[d->sampler] == d) {
            publish_pool(d, 1);
            active[d->sampler] = NULL;
        }
        nvn_hm_clear(&d->entries, free);
        free(d->entries.keys);
        free(d->entries.vals);
        free(d);
        p->descriptors = NULL;
    }
    plat_mutex_unlock(&lock);
}

static void store(const dpool_t *p, int id, const Descriptor *value, int sampler) {
    if (!p || !p->descriptors || id < 0 || id >= p->n || p->descriptors->sampler != sampler)
        rt_fatal("nvn: invalid descriptor slot %d", id);
    plat_mutex_lock(&lock);
    NvnDescriptors *d = p->descriptors;
    Descriptor *entry = nvn_hm_get(&d->entries, &id);
    if (!entry) {
        entry = malloc(sizeof *entry);
        if (!entry) rt_fatal("nvn: allocating descriptor");
        nvn_hm_put(&d->entries, &id, entry);
    }
    *entry = *value;
    if (active[sampler] == d) publish(id, entry, sampler);
    plat_mutex_unlock(&lock);
}

void nvn_dpool_texture(const dpool_t *p, int id, const tex_t *t, const view_t *v) {
    Descriptor d = {.texture = *t, .has_view = v != NULL};
    if (v) d.view = *v;
    store(p, id, &d, 0);
}

void nvn_dpool_sampler(const dpool_t *p, int id, const samp_par *s) {
    Descriptor d = {.sampler = *s};
    store(p, id, &d, 1);
}

void nvn_dpool_bind(const dpool_t *p, int sampler) {
    plat_mutex_lock(&lock);
    NvnDescriptors *d = p ? p->descriptors : NULL;
    if (d && d->sampler != sampler) rt_fatal("nvn: wrong descriptor pool kind");
    if (active[sampler] != d) {
        publish_pool(active[sampler], 1);
        publish_pool(d, 0);
        active[sampler] = d;
    }
    plat_mutex_unlock(&lock);
}
