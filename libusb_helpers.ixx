module;

#include <iostream>
#include <span>
#include <variant>
#include <vector>

export module libusb_helpers;

import result_handling;

extern "C" {
#include <libusb-1.0/libusb.h>
}

export namespace libusb_helpers {
    int init_context(libusb_context **ctx) {
        libusb_init_option opts[] = {
            {LIBUSB_OPTION_LOG_LEVEL, {.ival = LIBUSB_LOG_LEVEL_WARNING}}
        };

        const int result = libusb_init_context(ctx, opts, 1);

        if (result != LIBUSB_SUCCESS) {
            std::cerr << "Critical: Failed to init libusb: " << libusb_error_name(result) << '\n';
        }
        return result;
    }

    int open_device(libusb_device_handle **handle, libusb_context *ctx, int VID, int PID) {
        // discover devices

        libusb_device **list;
        libusb_device *found = nullptr;

        const ssize_t cnt = libusb_get_device_list(ctx, &list);

        if (cnt < 0) {
            std::cout << "No devices found." << std::endl;
            return -1;
        }

        int err = 0;
        libusb_device_descriptor desc{};

        for (ssize_t i = 0; i < cnt; i++) {
            libusb_device *device = list[i];

            int status = libusb_get_device_descriptor(device, &desc);
            //std::cout << "libusb_get_device_descriptor: status: " << status << '\n';
            //std::cout << "Device found: vendor id: " << desc.idVendor << ", product id: " << desc.idProduct << '\n';
            if (desc.idVendor == VID && desc.idProduct == PID) {
                found = device;
                std::cout << "Device found: vendor id: " << desc.idVendor << ", product id: " << desc.idProduct << '\n';
                break;
            }
        }

        // open device
        if (found) {
            err = libusb_open(found, handle);
            if (err == LIBUSB_SUCCESS) {
                // ok
                unsigned char manufacturer[256] = {0};
                unsigned char product[256] = {0};
                if (desc.iManufacturer > 0) {
                    int r = libusb_get_string_descriptor_ascii(
                        *handle, desc.iManufacturer, manufacturer, sizeof(manufacturer)
                    );
                    if (r > 0) {
                        printf("Manufacturer: %s\n", manufacturer);
                    }
                }

                // 3. Fetch Product string (if index > 0)
                if (desc.iProduct > 0) {
                    int r = libusb_get_string_descriptor_ascii(
                        *handle, desc.iProduct, product, sizeof(product)
                    );
                    if (r > 0) {
                        printf("Product: %s\n", product);
                    }
                }
            } else if (err == LIBUSB_ERROR_ACCESS) {
                std::cerr << "Device could not be opened. Access denied." << std::endl;
            } else {
                std::cerr << "Device could not be opened. Unknown error:" << err << std::endl;
            }
        }

        // clean up
        libusb_free_device_list(list, 1);

        if (!found || !*handle || err != LIBUSB_SUCCESS) {
            // libusb_exit(ctx); // TODO: consider moving / removing
            std::cerr << "Device not found or opened, for vendor ID: " << VID << " and product ID: " << PID << '\n';
            return err;
        }

        return LIBUSB_SUCCESS;
    }

    int detach_kernal_driver(libusb_device_handle *handle, libusb_context *ctx) {
        int result = libusb_set_auto_detach_kernel_driver(handle, 1);

        if (result != LIBUSB_SUCCESS) {
            // libusb_close(handle);
            // libusb_exit(ctx);
            std::cerr << "Error detaching kernel driver" << libusb_error_name(result) << '\n';
        }
        return result;
    }

    int claim_interface(libusb_device_handle *handle, libusb_context *ctx) {
        const int result = libusb_claim_interface(handle, 0);

        if (result != LIBUSB_SUCCESS) {
            // libusb_close(handle);
            // libusb_exit(ctx);
            std::cerr << "Error claiming interface: " << libusb_error_name(result) << '\n';
        }
        return result;
    }

    void cleanup(libusb_device_handle *handle, libusb_context *ctx) {
        // ignores errors from release and attach
        if (handle != nullptr) {
            libusb_release_interface(handle, 0);
            libusb_attach_kernel_driver(handle, 0);
            libusb_close(handle);
            libusb_exit(ctx); // fails if handle is null
        }
    }


    int connect_to_device(libusb_device_handle **handle, libusb_context **ctx, int vendor_id, int product_id) {
        int result = init_context(ctx);

        if (result != LIBUSB_SUCCESS) {
            return result;
        }

        result = open_device(handle, *ctx, vendor_id, product_id);
        if (result != LIBUSB_SUCCESS) {
            return result;
        }

        result = detach_kernal_driver(*handle, *ctx);
        if (result != LIBUSB_SUCCESS) {
            return result;
        }

        return claim_interface(*handle, *ctx);
    }


    // Helper function to manage bulk write cycles safely
    Result usb_write(libusb_device_handle *handle, libusb_context *ctx, std::span<unsigned char> payload) {
        int transferred = 0;

        if (int res = libusb_bulk_transfer(handle, 0x01, payload.data(), static_cast<int>(payload.size()), &transferred,
                                           5000); res != LIBUSB_SUCCESS) {
            std::cerr << "USB Write Failed: " << libusb_strerror(res) << '\n';
            return Result::ERROR;
        }

        //std::cout << "Transferred " << transferred << " bytes to device." << '\n';
        return Result::OK;
    }


    // Helper function to manage bulk read cycles safely
    std::variant<std::vector<unsigned char>, Result>
    usb_read(libusb_device_handle *handle, libusb_context *ctx, int payload_size, int timeout) {
        std::vector<unsigned char> payload(payload_size);

        int received = 0;

        if (int res = libusb_bulk_transfer(handle, 0x81, payload.data(), static_cast<int>(payload.capacity()),
                                           &received,
                                           timeout); res != LIBUSB_SUCCESS) {
            std::cerr << "USB Read Failed: " << libusb_strerror(res) << '\n';
            return Result::ERROR;
        }

        if (received == 0) {
            std::cerr << "No data received from device." << '\n';
            return Result::NO_DATA_READ;
        }

        payload.resize(received);

        // std::cout << "Received " << received << " bytes from device." << '\n';

        return payload;
    }
}
