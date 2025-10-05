#ifndef IMAGE_LOADER_H
#define IMAGE_LOADER_H

#include <lvgl.h>
#include <stdint.h>

namespace image_loader {

/**
 * Load image file into RAM and create LVGL image descriptor
 *
 * @param filepath Path to image file (e.g., "F:/star.bin")
 * @param img_dsc Pointer to image descriptor to fill
 * @param buffer_ptr Output pointer to allocated buffer (for cleanup later)
 * @return true if successful, false otherwise
 */
bool loadImageToRAM(const char* filepath, lv_img_dsc_t* img_dsc, uint8_t** buffer_ptr);

/**
 * Free image buffer allocated by loadImageToRAM
 *
 * @param buffer Pointer returned from loadImageToRAM
 */
void freeImageBuffer(uint8_t* buffer);

} // namespace image_loader

#endif // IMAGE_LOADER_H
