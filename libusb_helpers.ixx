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
        *handle = libusb_open_device_with_vid_pid(ctx, VID, PID);

        if (!*handle) {
            libusb_exit(ctx);
            std::cerr << "Critical: Device not found" << '\n';
            return -1;
        }
        return LIBUSB_SUCCESS;
    }

    int detach_kernal_driver(libusb_device_handle *handle, libusb_context *ctx) {
        int result = libusb_set_auto_detach_kernel_driver(handle, 1);

        if (result != LIBUSB_SUCCESS) {
            libusb_close(handle);
            libusb_exit(ctx);
            std::cerr << "Critical: Error detaching kernel driver" << libusb_error_name(result) << '\n';
        }
        return result;
    }

    int claim_interface(libusb_device_handle *handle, libusb_context *ctx) {
        const int result = libusb_claim_interface(handle, 0);

        if (result != LIBUSB_SUCCESS) {
            libusb_close(handle);
            libusb_exit(ctx);
            std::cerr << "Critical: Error claiming interface: " << libusb_error_name(result) << '\n';
        }
        return result;
    }

    void cleanup(libusb_device_handle *handle, libusb_context *ctx) {
        if (handle != nullptr) {
            libusb_release_interface(handle, 0);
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

        std::cout << "Transferred " << transferred << " bytes to device." << '\n';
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

        std::cout << "Received " << received << " bytes from device." << '\n';

        return payload;
    }
}
