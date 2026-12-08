#include <gpiod.h>
#include <iostream>

void check_kernel_pin_debounce(const char* chip_path, unsigned int pin) {
    struct gpiod_chip *chip = gpiod_chip_open(chip_path);
    if (!chip) return;

    struct gpiod_line_info *info = gpiod_chip_get_line_info(chip, pin);
    if (info) {

        unsigned long active_debounce_us = gpiod_line_info_get_debounce_period_us(info);
        std::cout << "Pin " << pin << " Kernel Debounce: " 
                  << active_debounce_us << " us\n";
        gpiod_line_info_free(info);
    }

    gpiod_chip_close(chip);
}

int main() {
check_kernel_pin_debounce("/dev/gpiochip0", 17);
}