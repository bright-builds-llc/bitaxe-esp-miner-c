# OLED flush regression

The Ultra 205 running `29d40bce` showed a blank panel with the watchdog repeatedly sampling `taskLVGL` in `wait_for_flushing`. On ESP-IDF 6.1 the I2C panel driver calls the color completion callback only after a successful write. The LVGL port does not propagate a panel draw error. The default LVGL wait spins if the callback is skipped.

Run after ESP-IDF has resolved the pinned managed components.

```bash
cmake -S test/oled_flush -B build/oled-host -G Ninja
cmake --build build/oled-host --target oled_flush oled_changes
ctest --test-dir build/oled-host --output-on-failure
```

The host test uses LVGL's real refresh loop with two buffers, monochrome full frames and a simulated blocking panel. With the original default wait, even one failed write times out. The OLED wait hook returns after the synchronous transfer has already ended, allowing LVGL to clear its flag and render the next full frame. The success case and the cases with one and twelve lost completions must all deliver three subsequent successful writes. The I2C transfer timeout separately bounds the driver call.

This assumes the shared bus remains synchronous. Revisit the hook before enabling queued transfers. I80 remains on its normal asynchronous completion path. This test does not identify why the field transfer failed or prove long-duration hardware reliability.

## Changed pages

The port renders a full monochrome image and converts it to native pages of eight rows. The OLED adapter compares those bytes with the last successful write just before the synchronous transfer. It skips identical frames. The first frame, a wake and a failed write all require the next transfer to cover the whole screen. After an error the adapter allows 500 ms for the shared bus to recover.

SSD1306 and SSD1309 take packed bytes for a range of columns within one page. Wider changes use consecutive full pages. SH1107 indexes from the start of the original image using absolute page numbers and the right edge as its stride, so it always receives full-width pages and the original pointer. The control handle retains mirror and axis settings. The adapter swaps the window coordinates back for 90° and 270° before the controller swaps them into physical coordinates.

`oled_changed_pages` reconstructs simulated panel RAM for all four OLED sizes and both axis orders. It checks skips, a corner update, multi-page changes, torn transfers and wake. It also exercises all seven animations. Recheck these assumptions when changing LVGL, its ESP port or either panel driver. Physical frame timing and sensor contention require hardware measurements.
