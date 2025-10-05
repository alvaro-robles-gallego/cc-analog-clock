#include "image_loader.h"
#include <FFat.h>
#include <Arduino.h>

namespace image_loader {

bool loadImageToRAM(const char* filepath, lv_img_dsc_t* img_dsc, uint8_t** buffer_ptr) {
    File file = FFat.open(filepath, "r");
    if (!file) {
        Serial.printf("[IMG] Failed to open: %s\n", filepath);
        return false;
    }

    size_t file_size = file.size();
    Serial.printf("[IMG] Loading %s (%d bytes) to RAM...\n", filepath, file_size);

    // Allocate buffer in PSRAM (or heap if PSRAM not available)
    uint8_t* buffer = (uint8_t*)ps_malloc(file_size);
    if (!buffer) {
        Serial.printf("[IMG] PSRAM allocation failed, trying heap...\n");
        buffer = (uint8_t*)malloc(file_size);
    }

    if (!buffer) {
        Serial.printf("[IMG] Failed to allocate %d bytes\n", file_size);
        file.close();
        return false;
    }

    // Read entire file into RAM
    size_t bytes_read = file.read(buffer, file_size);
    file.close();

    if (bytes_read != file_size) {
        Serial.printf("[IMG] Read error: got %d, expected %d\n", bytes_read, file_size);
        free(buffer);
        return false;
    }

    // Parse LVGL binary image header (first bytes contain metadata)
    lv_img_header_t* header = (lv_img_header_t*)buffer;

    // Fill in image descriptor
    img_dsc->header.always_zero = 0;
    img_dsc->header.w = header->w;
    img_dsc->header.h = header->h;
    img_dsc->header.cf = header->cf;
    img_dsc->data_size = file_size - sizeof(lv_img_header_t);
    img_dsc->data = buffer + sizeof(lv_img_header_t);  // Point to pixel data after header

    *buffer_ptr = buffer;  // Return buffer pointer so caller can free it later

    Serial.printf("[IMG] Loaded: %dx%d, cf=%d, data_size=%d\n",
                  img_dsc->header.w, img_dsc->header.h,
                  img_dsc->header.cf, img_dsc->data_size);

    return true;
}

void freeImageBuffer(uint8_t* buffer) {
    if (buffer) {
        free(buffer);
    }
}

} // namespace image_loader
