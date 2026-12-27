# OLED flush regression

The Ultra 205 running `29d40bce` showed a blank panel with the watchdog repeatedly sampling `taskLVGL` in `wait_for_flushing`. On ESP-IDF 6.1 the I2C panel driver calls the color completion callback only after a successful write. The LVGL port does not propagate a panel draw error. The default LVGL wait spins if the callback is skipped.

Run after ESP-IDF has resolved the pinned managed components.

```bash
cmake -S test/oled_flush -B build/oled-host -G Ninja
cmake --build build/oled-host --target oled_flush
ctest --test-dir build/oled-host --output-on-failure
```

The host test uses LVGL's real refresh loop with two buffers, monochrome full frames and a simulated blocking panel. With the original default wait, even one failed write times out. The OLED wait hook returns after the synchronous transfer has already ended, allowing LVGL to clear its flag and render the next full frame. The success case and the cases with one and twelve lost completions must all deliver three subsequent successful writes. The I2C transfer timeout separately bounds the driver call.

This assumes the shared bus remains synchronous. Revisit the hook before enabling queued transfers. I80 remains on its normal asynchronous completion path. This test does not identify why the field transfer failed or prove long-duration hardware reliability.
