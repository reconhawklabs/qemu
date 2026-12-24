#ifndef EDID_H
#define EDID_H

#define EDID_NAME_MAX_LENGTH 12

typedef struct qemu_edid_info {
    char *vendor; /* http://www.uefi.org/pnp_id_list */
    char *name;
    char *serial;
    uint16_t    width_mm;
    uint16_t    height_mm;
    uint32_t    prefx;
    uint32_t    prefy;
    uint32_t    maxx;
    uint32_t    maxy;
    uint32_t    refresh_rate;
    uint16_t    product; /* 0: 0x1234 */
    uint8_t     week;    /* of manufacture; 0: 42 */
    uint16_t    year;    /* of manufacture; 0: 2014 */
} qemu_edid_info;

void qemu_edid_generate(uint8_t *edid, size_t size,
                        qemu_edid_info *info);
size_t qemu_edid_size(uint8_t *edid);
void qemu_edid_region_io(MemoryRegion *region, Object *owner,
                         uint8_t *edid, size_t size);

uint32_t qemu_edid_dpi_to_mm(uint32_t dpi, uint32_t res);

#define DEFINE_EDID_PROPERTIES(_state, _edid_info)                         \
    DEFINE_PROP_UINT32("xres", _state, _edid_info.prefx, 0),               \
    DEFINE_PROP_UINT32("yres", _state, _edid_info.prefy, 0),               \
    DEFINE_PROP_UINT32("xmax", _state, _edid_info.maxx, 0),                \
    DEFINE_PROP_UINT32("ymax", _state, _edid_info.maxy, 0),                \
    DEFINE_PROP_UINT32("refresh_rate", _state, _edid_info.refresh_rate, 0),\
    DEFINE_PROP_STRING("x-edid-vendor", _state, _edid_info.vendor),        \
    DEFINE_PROP_STRING("x-edid-name", _state, _edid_info.name),            \
    DEFINE_PROP_STRING("x-edid-serial", _state, _edid_info.serial),        \
    DEFINE_PROP_UINT16("x-edid-product", _state, _edid_info.product, 0),   \
    DEFINE_PROP_UINT8("x-edid-week", _state, _edid_info.week, 0),          \
    DEFINE_PROP_UINT16("x-edid-year", _state, _edid_info.year, 0)

#endif /* EDID_H */
