#include <bitset>
#include <chrono>
#include <filesystem>
#include <format>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <ranges>
#include <vector>
#include <variant>

#include <argh.h>

extern "C" {
#include <libusb-1.0/libusb.h>
}


import PHD_20601;
import helpers;
import result_handling;
import libusb_helpers;
import PHD_10417;


namespace {
    constexpr auto VID = 0x173a; // Roche Diagnostics Vendor ID
    constexpr auto PID = 0x21d6;

    constexpr auto DEVICE_COMM_TIMEOUT_MS = 10000;
    constexpr auto TX_PACKET_SIZE = 224;
    constexpr auto RX_PACKET_SIZE = 896;

    bool is_result_valid(std::span<const unsigned char> payload) {
        return payload.size() >= 10 && payload[0] == 0xe7 && payload[1] == 0x00;
    }

    bool is_error_result(std::span<const unsigned char> payload) {
        return payload.size() >= 10 && payload[8] == 0x03 && payload[9] == 0x00;
    }

    bool is_reject_result(std::span<const unsigned char> payload) {
        return payload.size() >= 10 && payload[8] == 0x04 && payload[9] == 0x00;
    }

    bool debug_messages = false;
    std::string provided_filename;

    enum MeasurementUnit {
        MMOL_PER_L, // millimoles per liter
        MG_PER_DL // milligrams per deciliter
    };

    MeasurementUnit output_measurement_unit = MMOL_PER_L;

    struct Measurement {
        std::chrono::year_month_day date{};
        std::chrono::hh_mm_ss<std::chrono::seconds> time;
        float value{};
    };

    std::map<int, Measurement> measurements{};

    struct AssoctionRequestResult {
        std::uint16_t config_id{};
        std::vector<std::uint8_t> system_id{};
    };


    void print_help(const std::string &app_name) {
        std::cout << "Usage: " << app_name << " [OPTION]...\n\
Read measurements from Roche Acuu-Chek glucose meter device \n\
\n\
  -d, --debug                  display debug messages\n\
  -u, --unit=UNIT              choose output measurement unit. UNIT types are [mmol] (for mmol per liter; default unit) or [mg] (mg per dL)\n\
  -f, --filename=FILENAME      set output filename. Overrides automatic filename creation.\n\
\n";
    }


    bool parse_options(const char **argv) {
        argh::parser cmdl({"-u", "--unit", "-f", "-s", "--scan-interval"});
        cmdl.parse(argv);

        const std::filesystem::path fullPath = cmdl[0];
        const auto app_name = fullPath.filename().string();

        debug_messages = cmdl[{"d", "debug", "v", "verbose"}];

        if (debug_messages) {
            std::cout << "Debug mode is on\n";
        }

        if (cmdl[{"h", "help"}]) {
            print_help(app_name);
            return false;
        }


        if (const std::string provided_unit = cmdl({"u", "unit"}).str(); !provided_unit.empty()) {
            if (provided_unit == "mmol") {
                if (debug_messages) {
                    std::cout << "Provided unit = mmol/L (EU)\n";
                }
                output_measurement_unit = MMOL_PER_L;
            } else if (provided_unit == "mg") {
                if (debug_messages) {
                    std::cout << "Provided unit = mg/dL (US)\n";
                }
                output_measurement_unit = MG_PER_DL;
            } else {
                std::cerr << "Invalid value for unit: " << provided_unit << '\n';
                return false;
            }
        }

        if (const std::string filename_str = cmdl({"f", "filename"}).str(); !filename_str.empty()) {
            provided_filename = filename_str;
        }

        return true;
    }


    [[nodiscard]] std::variant<AssoctionRequestResult, Result> read_association_request(
        libusb_device_handle *handle, libusb_context *ctx) {
        AssoctionRequestResult result{};

        auto usb_read_result = libusb_helpers::usb_read(handle, ctx, TX_PACKET_SIZE, DEVICE_COMM_TIMEOUT_MS);

        if (auto *error = std::get_if<Result>(&usb_read_result)) {
            std::cerr << "Failed to read association request packet from device" << '\n';
            return *error;
        }


        auto &aarq = std::get<std::vector<unsigned char> >(usb_read_result);

        if (debug_messages) {
            std::cout << "Received " << aarq.size() << " bytes from device." << '\n';
        }


        // Validate packet according to 20601
        if (!PHD_20601::validators::packet_has_minium_size(aarq)) {
            std::cerr << "Request packet from device too small" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::packet_has_known_apdu_type(aarq)) {
            std::cerr << "Request packet from device has unknown or invalid APDU type" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::packet_has_valid_reported_length(aarq)) {
            std::cerr << "Request packet from device has invalid reported length" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::packet_has_expected_apdu_type(
            aarq, static_cast<std::uint8_t>(PHD_20601::ApduType::AssociationRequest))) {
            std::cerr << "Request packet from device has unexpected APDU type" << '\n';
            return Result::ERROR;
        }

        auto aarq_apdu_result = PHD_20601::AarqApdu::from_bytes(aarq);

        if (!aarq_apdu_result.has_value()) {
            std::cerr << "Failed to parse request packet from device" << '\n';
            return Result::ERROR;
        }

        const PHD_20601::AarqApdu &request = aarq_apdu_result.value();


        // Validate apdu according to 20601
        if (!PHD_20601::validators::has_valid_association_version(
            static_cast<std::uint32_t>(request.association_version))) {
            std::cerr << "Request packet from device has invalid association version" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::has_valid_data_proto_id(static_cast<std::uint16_t>(request.data_proto_id))) {
            std::cerr << "Request packet from device has invalid data proto id" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::has_valid_protocol_version(
            static_cast<std::uint32_t>(request.phd.protocol_version))) {
            std::cerr << "Request packet from device has invalid protocol version" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::has_valid_encoding_rules(
            PHD_20601::helpers::reverse_bits(static_cast<std::uint16_t>(request.phd.encoding_rules.to_ulong())))) {
            std::cerr << "Request packet from device has invalid encoding rules" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::has_valid_nomenclature_version(
            static_cast<std::uint32_t>(request.phd.nomenclature_version))) {
            std::cerr << "Request packet from device has invalid nomenclature version" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::has_valid_functional_units(
            PHD_20601::helpers::reverse_bits(static_cast<std::uint16_t>(request.phd.functional_units.to_ulong())))) {
            std::cerr << "Request packet from device has invalid functional units" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::has_valid_system_type(static_cast<std::uint32_t>(request.phd.system_type))) {
            std::cerr << "Request packet from device has invalid system type" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::has_valid_system_id(request.phd.system_id)) {
            std::cerr << "Request packet from device has invalid system id" << '\n';
            return Result::ERROR;
        }


        // validate apdu according to 10417
        if (!PHD_10417::validators::has_valid_association_version(request)) {
            std::cerr << "Request packet from device has invalid association version" << '\n';
            return Result::ERROR;
        }

        if (!PHD_10417::validators::has_valid_data_proto_id(request)) {
            std::cerr << "Request packet from device has invalid data protocol id" << '\n';
            return Result::ERROR;
        }

        if (!PHD_10417::validators::has_valid_protocol_version(request)) {
            std::cerr << "Request packet from device has invalid protocol version" << '\n';
            return Result::ERROR;
        }


        if (!PHD_10417::validators::has_valid_encoding_rules(request)) {
            std::cerr << "Request packet from device has invalid encoding rules" << '\n';
            return Result::ERROR;
        }

        if (!PHD_10417::validators::has_valid_nomenclature_version(request)) {
            std::cerr << "Request packet from device has invalid nomenclature version" << '\n';
            return Result::ERROR;
        }

        if (!PHD_10417::validators::has_valid_functional_units(request)) {
            std::cerr << "Request packet from device has invalid functional units" << '\n';
            return Result::ERROR;
        }

        if (!PHD_10417::validators::has_valid_system_type(request)) {
            std::cerr << "Request packet from device has invalid system type" << '\n';
            return Result::ERROR;
        }

        if (!PHD_10417::validators::has_valid_data_req_modes(request)) {
            std::cerr << "Request packet from device has invalid data request modes" << '\n';
            return Result::ERROR;
        }

        if (!PHD_10417::validators::has_valid_data_req_mode_count(request)) {
            std::cerr << "Request packet from device has invalid data" << '\n';
            return Result::ERROR;
        }

        result.config_id = static_cast<std::uint16_t>(request.phd.config_id);
        result.system_id = request.phd.system_id;

        return result;
    }

    Result write_association_abort(libusb_device_handle *handle, libusb_context *ctx, PHD_20601::AbortReason reason) {
        PHD_20601::AbrtApdu abrt_apdu{};
        abrt_apdu.reason = reason;

        abrt_apdu.print();

        auto abrt_apdu_bytes = abrt_apdu.to_bytes();

        //printing::print_payload_as_hexstring(abrt_apdu_bytes);

        return libusb_helpers::usb_write(handle, ctx, abrt_apdu_bytes);
    }

    Result write_association_response(libusb_device_handle *handle, libusb_context *ctx,
                                      const std::vector<uint8_t> &system_id, PHD_20601::AssociateResult result) {
        // TDDO: handle functional units correctly
        PHD_20601::AareApdu response = PHD_10417::create_association_response(system_id, result);

        // Validate response?

        //response.print();

        auto response_bytes = response.to_bytes();

        //printing::print_payload_as_hexstring(response_bytes);

        return libusb_helpers::usb_write(handle, ctx, response_bytes);
    }

    Result write_association_release_request(libusb_device_handle *handle, libusb_context *ctx,
                                             PHD_20601::ReleaseRequestReason reason) {
        PHD_20601::RlrqApdu rlrq_apdu{};
        rlrq_apdu.reason = reason;

        if (debug_messages) {
            rlrq_apdu.print();
        }

        auto response_bytes = rlrq_apdu.to_bytes();

        if (debug_messages) {
            printing::print_payload_as_hexstring(response_bytes);
        }

        return libusb_helpers::usb_write(handle, ctx, response_bytes);
    }


    [[nodiscard]] std::variant<PHD_20601::PrstApdu, Result> read_confirmed_event_report(
        libusb_device_handle *handle, libusb_context *ctx) {
        PHD_20601::PrstApdu result{};

        auto usb_read_result = libusb_helpers::usb_read(handle, ctx, RX_PACKET_SIZE, DEVICE_COMM_TIMEOUT_MS);

        if (auto *error = std::get_if<Result>(&usb_read_result)) {
            std::cerr << "Failed to read event configuration packet from device" << '\n';
            return *error;
        }

        auto rx_buf = std::get<std::vector<uint8_t> >(usb_read_result);

        //std::cout << "Configuration Report Payload: " << rx_buf.size() << " bytes " << '\n';
        if (debug_messages) {
            printing::print_payload_as_hexstring(rx_buf);
        }


        // Validate packet according to 20601
        if (!PHD_20601::validators::packet_has_minium_size(rx_buf)) {
            std::cerr << "Packet from device too small" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::packet_has_known_apdu_type(rx_buf)) {
            std::cerr << "Packet from device has unknown or invalid APDU type" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::packet_has_valid_reported_length(rx_buf)) {
            std::cerr << "Packet from device has invalid reported length" << '\n';
            return Result::ERROR;
        }

        if (!PHD_20601::validators::packet_has_expected_apdu_type(
            rx_buf, static_cast<std::uint8_t>(PHD_20601::ApduType::PresentationAPDU))) {
            std::cerr << "Packet from device has unexpected APDU type" << '\n';
            return Result::ERROR;
        }

        auto prst_result = PHD_20601::PrstApdu::from_bytes(rx_buf);

        // if (!prst_result.has_value()) {
        //     std::cerr << "Failed to parse configuration report packet" << '\n';
        // }

        const PHD_20601::PrstApdu &event_report = prst_result;
        //configReport.print();

        /*
                // Validate apdu according to 20601
                if (!PHD_20601::validators::has_valid_association_version(
                    static_cast<std::uint32_t>(configReport.association_version))) {
                    std::cerr << "Request packet from device has invalid association version" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_20601::validators::has_valid_data_proto_id(static_cast<std::uint16_t>(configReport.data_proto_id))) {
                    std::cerr << "Request packet from device has invalid data proto id" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_20601::validators::has_valid_protocol_version(
                    static_cast<std::uint32_t>(configReport.phd.protocol_version))) {
                    std::cerr << "Request packet from device has invalid protocol version" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_20601::validators::has_valid_encoding_rules(
                    PHD_20601::helpers::reverse_bits(static_cast<std::uint16_t>(configReport.phd.encoding_rules.to_ulong())))) {
                    std::cerr << "Request packet from device has invalid encoding rules" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_20601::validators::has_valid_nomenclature_version(
                    static_cast<std::uint32_t>(configReport.phd.nomenclature_version))) {
                    std::cerr << "Request packet from device has invalid nomenclature version" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_20601::validators::has_valid_functional_units(
                    PHD_20601::helpers::reverse_bits(static_cast<std::uint16_t>(configReport.phd.functional_units.to_ulong())))) {
                    std::cerr << "Request packet from device has invalid functional units" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_20601::validators::has_valid_system_type(static_cast<std::uint32_t>(configReport.phd.system_type))) {
                    std::cerr << "Request packet from device has invalid system type" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_20601::validators::has_valid_system_id(configReport.phd.system_id)) {
                    std::cerr << "Request packet from device has invalid system id" << '\n';
                    return Result::ERROR;
                }


                // validate apdu according to 10417
                if (!PHD_10417::validators::has_valid_association_version(configReport)) {
                    std::cerr << "Request packet from device has invalid association version" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_10417::validators::has_valid_data_proto_id(configReport)) {
                    std::cerr << "Request packet from device has invalid data protocol id" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_10417::validators::has_valid_protocol_version(configReport)) {
                    std::cerr << "Request packet from device has invalid protocol version" << '\n';
                    return Result::ERROR;
                }


                if (!PHD_10417::validators::has_valid_encoding_rules(configReport)) {
                    std::cerr << "Request packet from device has invalid encoding rules" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_10417::validators::has_valid_nomenclature_version(configReport)) {
                    std::cerr << "Request packet from device has invalid nomenclature version" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_10417::validators::has_valid_functional_units(configReport)) {
                    std::cerr << "Request packet from device has invalid functional units" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_10417::validators::has_valid_system_type(configReport)) {
                    std::cerr << "Request packet from device has invalid system type" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_10417::validators::has_valid_data_req_modes(configReport)) {
                    std::cerr << "Request packet from device has invalid data request modes" << '\n';
                    return Result::ERROR;
                }

                if (!PHD_10417::validators::has_valid_data_req_mode_count(configReport)) {
                    std::cerr << "Request packet from device has invalid data" << '\n';
                    return Result::ERROR;
                }
        */
        return event_report;
    }

    Result write_get_operation(libusb_device_handle *handle, libusb_context *ctx,
                               std::uint16_t object_handle) {
        PHD_20601::PrstApdu prst_apdu{};
        prst_apdu.data_apdu.invoke_id = 0x0001; // whatever
        prst_apdu.data_apdu.message = PHD_20601::DataApduMessage::RoivCmipGet;
        prst_apdu.data_apdu.obj_handle = object_handle;

        if (debug_messages) {
            prst_apdu.print();
        }

        auto prst_apdu_bytes = prst_apdu.to_bytes();

        if (debug_messages) {
            printing::print_payload_as_hexstring(prst_apdu_bytes);
        }

        return libusb_helpers::usb_write(handle, ctx, prst_apdu_bytes);
    }


    [[nodiscard]] std::variant<PHD_20601::PrstApdu, Result> read_get_operation_result(
        libusb_device_handle *handle, libusb_context *ctx) {
        PHD_20601::PrstApdu result{};

        auto usb_read_result = libusb_helpers::usb_read(handle, ctx, RX_PACKET_SIZE, DEVICE_COMM_TIMEOUT_MS);

        if (auto *error = std::get_if<Result>(&usb_read_result)) {
            std::cerr << "Failed to read get operation result packet from device" << '\n';
            return *error;
        }

        auto rx_buf = std::get<std::vector<uint8_t> >(usb_read_result);

        const PHD_20601::PrstApdu &getResult = PHD_20601::PrstApdu::from_bytes(rx_buf);
        //getResult.print();

        return getResult;
    }


    bool has_error(std::variant<PHD_20601::PrstApdu, Result> operation_result) {
        if (auto *err_ptr = std::get_if<Result>(&operation_result)) {
            std::cerr << "Read error: " << static_cast<std::uint8_t>(*err_ptr) << '\n';
            return true;
        }
        return false;
    }


    void write_measurements_to_file() {
        if (measurements.empty()) {
            std::cerr << "No measurements to write.\n";
            return;
        }

        auto now = std::chrono::system_clock::now();
        std::chrono::zoned_time local_time{std::chrono::current_zone(), now};

        std::string output_filename;

        output_filename = "glucose_measurements" + std::format("_{:%Y%m%d_%H%M%S}.csv",
                                                               std::chrono::floor<std::chrono::seconds>(
                                                                   local_time.get_local_time()));

        std::filesystem::remove(output_filename);
        std::ofstream outFile(output_filename);

        if (!outFile.is_open()) {
            std::cerr << "Error: Could not open the file: " << output_filename << "\n";
            outFile.close();
            return;
        }


        // Header
        outFile << "date_time,measured_value\n";

        for (auto &[date, time, value]: measurements | std::views::values) {
            if (output_measurement_unit == MG_PER_DL) {
                value *= 18.02f;
            }

            outFile << std::format("{:%Y-%m-%d}", date) << " ";
            outFile << std::format("{:%H:%M:%S}", time) << ",";
            outFile << std::fixed << std::setprecision(1) << value;
            outFile << "\n";
        }

        outFile.close();

        std::cout << "Wrote measurements to file: " << output_filename << "\n";
    }
}


int main(int argc, const char *argv[]) {
    if (!parse_options(argv)) {
        return EXIT_FAILURE;
    }

    std::cout << std::unitbuf;

    libusb_context *ctx = nullptr;
    libusb_device_handle *handle = nullptr;

    // 1. Connect to device
    int result = libusb_helpers::connect_to_device(&handle, &ctx, VID, PID);
    if (result != LIBUSB_SUCCESS) {
        std::cerr << "Failed to connect to device.\n";
        libusb_helpers::cleanup(handle, ctx);
        return EXIT_FAILURE;
    }

    std::cout << "Connected to device" << '\n';
    //std::cout << std::endl;


    // 2. Read association request
    if (debug_messages) {
        std::cout << "<-- Reading association request" << '\n';
    }

    auto association_request_result = read_association_request(handle, ctx);

    // TODO: change to generic error handle
    if (auto *err_ptr = std::get_if<Result>(&association_request_result)) {
        std::cerr << "Read error: " << static_cast<std::uint8_t>(*err_ptr) << '\n';
        // TODO: change to goto cleanup handler and return sane exit result
        libusb_helpers::cleanup(handle, ctx);
        return EXIT_FAILURE;
    }

    auto association_request = std::get<AssoctionRequestResult>(association_request_result);

    if (debug_messages) {
        std::cout << "Association request: config_id : " << association_request.config_id << '\n';
        std::cout << "Association request: system_id : " << PHD_20601::helpers::vector_to_hex(
                    association_request.system_id)
                << '\n';
        std::cout << std::endl;
    }


    // 3. Write association response
    if (debug_messages) {
        std::cout << "--> Writing association response" << '\n';
    }

    Result write_result = write_association_response(handle, ctx, association_request.system_id,
                                                     PHD_20601::AssociateResult::AcceptedUnknownConfig);
    if (write_result != Result::OK) {
        std::cerr << "Failed to write association response" << '\n';
        libusb_helpers::cleanup(handle, ctx);
        return EXIT_FAILURE;
    }

    if (debug_messages) {
        std::cout << "Wrote association response to device." << '\n';
        std::cout << "Association response: system_id: " << PHD_20601::helpers::vector_to_hex(
            association_request.system_id) << '\n';
        std::cout << "Association response: result: " << static_cast<int>(
            PHD_20601::AssociateResult::AcceptedUnknownConfig) << '\n';
        std::cout << std::endl;
    }


    // 4. Read configuration report from device
    if (debug_messages) {
        std::cout << "<-- Reading configuration report from device" << '\n';
    }

    auto read_event_report_result = read_confirmed_event_report(handle, ctx);

    if (auto *err_ptr = std::get_if<Result>(&read_event_report_result)) {
        std::cerr << "Read error: " << static_cast<std::uint8_t>(*err_ptr) << '\n';
        libusb_helpers::cleanup(handle, ctx);
        return EXIT_FAILURE;
    }

    auto event_report = std::get<PHD_20601::PrstApdu>(read_event_report_result);
    if (debug_messages) {
        std::cout << "Configuration report APDU: " << '\n';
        event_report.print();
        std::cout << std::endl;
    }


    // 5. Writing configuration report response to device

    // Write PRST - configuration report response
    if (debug_messages) {
        std::cout << "Writing PRST - configuration report response" << '\n';
    }

    PHD_20601::PrstApdu configReportResponse = PHD_10417::create_config_report_response_accepted_config(event_report);
    if (debug_messages) {
        configReportResponse.print();
    }
    auto resp_bytes = configReportResponse.to_bytes();
    if (debug_messages) {
        printing::print_payload_as_hexstring(resp_bytes);
    }

    Result res = libusb_helpers::usb_write(handle, ctx, resp_bytes);
    if (res != Result::OK) {
        std::cerr << "Failed to write configuration report response" << '\n';
        libusb_helpers::cleanup(handle, ctx);
        return EXIT_FAILURE;
    }

    if (debug_messages) {
        std::cout << std::endl;
    }


    // 6. Writing get operation to MDS
    if (debug_messages) {
        std::cout << "--> Writing get operation" << '\n';
    }

    Result write_get_op_result = write_get_operation(handle, ctx, 5);
    if (write_get_op_result != Result::OK) {
        std::cerr << "Failed to write get operation" << '\n';
        libusb_helpers::cleanup(handle, ctx);
        return EXIT_FAILURE;
    }

    if (debug_messages) {
        std::cout << std::endl;
    }


    // 6. Read response from device
    if (debug_messages) {
        std::cout << "<-- Reading response from device" << '\n';
    }

    auto get_operation_result = read_get_operation_result(handle, ctx);

    if (has_error(get_operation_result)) {
        libusb_helpers::cleanup(handle, ctx);
        return EXIT_FAILURE;
    };

    auto get_op_res_apdu = std::get<PHD_20601::PrstApdu>(get_operation_result);

    if (debug_messages) {
        get_op_res_apdu.print();
        std::cout << std::endl;
    }


    // 7. Trigger segment transfer from agent / device
    if (debug_messages) {
        std::cout << "Writing TRIG-SEGMENT-DATA-XFER request" << '\n';
    }

    auto action_seg_trig_xfer_request = PHD_10417::create_action_seg_trig_xfer(1234, 5);
    auto action_seg_trig_xfer_request_bytes = action_seg_trig_xfer_request.to_bytes();
    libusb_helpers::usb_write(handle, ctx, action_seg_trig_xfer_request_bytes);

    if (debug_messages) {
        printing::print_payload_as_hexstring(action_seg_trig_xfer_request_bytes);
        action_seg_trig_xfer_request.print();
    }


    // 8. Read response from device
    if (debug_messages) {
        std::cout << "Reading response from device" << '\n';
    }

    auto rx_buf = libusb_helpers::usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);
    if (auto *err_ptr = std::get_if<Result>(&rx_buf)) {
        std::cerr << "Read error: " << static_cast<std::uint8_t>(*err_ptr) << '\n';
        libusb_helpers::cleanup(handle, ctx);
        return EXIT_FAILURE;
    }

    // todo: parse result - check result
    auto rx_buf_value = std::get<std::vector<std::uint8_t> >(rx_buf);
    if (debug_messages) {
        printing::print_payload_as_hexstring(rx_buf_value);
        std::cout << "Result valid: " << is_result_valid(rx_buf_value) << '\n';
        std::cout << "Result error: " << is_error_result(rx_buf_value) << '\n';
        std::cout << "Result reject: " << is_reject_result(rx_buf_value) << '\n';
    }

    bool expecting_segment_data = true;

    // Read event report from device
    if (debug_messages) {
        std::cout << "Reading segment data from device" << '\n';
    }

    int seq_no = 1;
    while (expecting_segment_data) {
        read_event_report_result = read_confirmed_event_report(handle, ctx);

        if (auto *err_ptr = std::get_if<Result>(&read_event_report_result)) {
            std::cerr << "Read error: " << static_cast<std::uint8_t>(*err_ptr) << '\n';
            libusb_helpers::cleanup(handle, ctx);
            return EXIT_FAILURE;
        }

        event_report = std::get<PHD_20601::PrstApdu>(read_event_report_result);
        if (debug_messages) {
            std::cout << "Event report APDU: " << '\n';
            event_report.print();
            std::cout << std::endl;
        }

        if (debug_messages) {
            std::cout << "SegmentDataEvent" << '\n';
            std::cout << "- segm-instance: " << event_report.data_apdu.segment_data_event.segm_data_event_descr.
                    segm_instance << '\n';
            std::cout << "- segm-evt-entry-index: " << event_report.data_apdu.segment_data_event.segm_data_event_descr.
                    segm_evt_entry_index << '\n';
            std::cout << "- segm-evt-entry-count: " << event_report.data_apdu.segment_data_event.segm_data_event_descr.
                    segm_evt_entry_count << '\n';
            std::cout << "- segm-evt-status: " << event_report.data_apdu.segment_data_event.segm_data_event_descr.
                    segm_evt_status.to_string() << '\n';
        }

        auto buffer = event_report.data_apdu.segment_data_event.segm_data_event_entries.data();
        for (int i = 0; i < event_report.data_apdu.segment_data_event.segm_data_event_descr.segm_evt_entry_count; i++) {
            if (debug_messages) {
                std::cout << "TS: " << '\n';
            }

            Measurement measurement{};
            uint16_t year = PHD_20601::helpers::bcd_to_int(buffer[0 + (i * 12)]) * 100 + PHD_20601::helpers::bcd_to_int(
                                buffer[1 + (i * 12)]);
            uint8_t month = PHD_20601::helpers::bcd_to_int(buffer[2 + (i * 12)]);
            uint8_t day = PHD_20601::helpers::bcd_to_int(buffer[3 + (i * 12)]);
            const auto ymd = std::chrono::year(year) / std::chrono::month(month) / std::chrono::day(day);
            measurement.date = ymd;
            if (debug_messages) {
                std::cout << " -- year: " << static_cast<int>(year) << '\n';
                std::cout << " -- month: " << static_cast<int>(month) << '\n';
                std::cout << " -- day: " << static_cast<int>(day) << '\n';
            }

            uint8_t hour = PHD_20601::helpers::bcd_to_int(buffer[4 + (i * 12)]);
            uint8_t minute = PHD_20601::helpers::bcd_to_int(buffer[5 + (i * 12)]);
            uint8_t second = PHD_20601::helpers::bcd_to_int(buffer[6 + (i * 12)]);
            uint8_t sec_fractions = PHD_20601::helpers::bcd_to_int(buffer[7 + (i * 12)]);

            const std::chrono::hh_mm_ss hms{
                std::chrono::hours(hour) + std::chrono::minutes(minute) + std::chrono::seconds(second)
            };
            measurement.time = hms;

            if (debug_messages) {
                std::cout << " -- hour: " << static_cast<int>(hour) << '\n';
                std::cout << " -- minute: " << static_cast<int>(minute) << '\n';
                std::cout << " -- second: " << static_cast<int>(second) << '\n';
                std::cout << " -- sec-fractions: " << static_cast<int>(sec_fractions) << '\n';
                std::cout << "Measurement: " << '\n';
            }
            double measured_value = PHD_20601::helpers::sfloat_to_float(
                                        buffer[8 + (i * 12)] << 8 | buffer[9 + (i * 12)]) / 18.016;
            if (debug_messages) {
                std::cout << " -- value: " << std::fixed << std::setprecision(1) << (measured_value) << '\n';
            }
            measurement.value = static_cast<float>(measured_value);
            if (debug_messages) {
                std::cout << " -- state: " << static_cast<std::uint16_t>(
                            buffer[10 + (i * 12)] << 8 | buffer[11 + (i * 12)])
                        << '\n';
            }
            measurements.insert({seq_no++, measurement});
        }

        if (event_report.data_apdu.segment_data_event.segm_data_event_descr.segm_evt_status.test(1)) {
            expecting_segment_data = false;
        }
    }

    if (debug_messages) {
        std::cout << std::endl;
    }


    /*
        rx_buf = libusb_helpers::usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);
        if (auto *err_ptr = std::get_if<Result>(&rx_buf)) {
                std::cerr << "Read error: " << static_cast<std::uint8_t>(*err_ptr) << '\n';
            libusb_helpers::cleanup(handle, ctx);
            return EXIT_FAILURE;
        }
        rx_buf_value =  std::get<std::vector<std::uint8_t>>(rx_buf);
        printing::print_payload_as_hexstring(rx_buf_value);
        std::cout << "Result valid: " << is_result_valid(rx_buf_value) << '\n';
        std::cout << "Result error: " << is_error_result(rx_buf_value) << '\n';
        std::cout << "Result reject: " << is_reject_result(rx_buf_value) << '\n';


    */


    // E.1 Write association release request
    if (debug_messages) {
        std::cout << "--> Writing association release request" << '\n';
    }

    write_result = write_association_release_request(handle, ctx, PHD_20601::ReleaseRequestReason::Normal);
    if (write_result != Result::OK) {
        std::cerr << "Failed to write association release request" << '\n';
        libusb_helpers::cleanup(handle, ctx);
        return -1;
    }
    if (debug_messages) {
        std::cout << std::endl;
    }

    // E.2 Read response from device
    if (debug_messages) {
        std::cout << "<-- Reading response from device" << '\n';
    }

    rx_buf = libusb_helpers::usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);

    if (std::holds_alternative<Result>(rx_buf)) {
        std::cerr << "Failed to read response from device" << '\n';
        libusb_helpers::cleanup(handle, ctx);
        return -1;
    }

    rx_buf_value = std::get<std::vector<std::uint8_t> >(rx_buf);
    if (debug_messages) {
        std::cout << "Received response from device: " << rx_buf_value.size() << " bytes" << '\n';
        printing::print_payload_as_hexstring(rx_buf_value);
        std::cout << "Result valid: " << is_result_valid(rx_buf_value) << '\n';
        std::cout << "Result error: " << is_error_result(rx_buf_value) << '\n';
        std::cout << "Result reject: " << is_reject_result(rx_buf_value) << '\n';
        std::cout << std::endl;
    }

    // // Read response from device
    // std::cout << "<-- Reading response from device" << '\n';
    //
    // rx_buf = libusb_helpers::usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);
    //
    // if (std::holds_alternative<Result>(rx_buf)) {
    //     std::cerr << "Failed to read response from device" << '\n';
    //     libusb_helpers::cleanup(handle, ctx);
    //     return -1;
    // }
    //
    // rx_buf_value = std::get<std::vector<std::uint8_t> >(rx_buf);
    // std::cout << "Received response from device: " << rx_buf_value.size() << " bytes" << '\n';
    // printing::print_payload_as_hexstring(rx_buf_value);
    // std::cout << "Result valid: " << is_result_valid(rx_buf_value) << '\n';
    // std::cout << "Result error: " << is_error_result(rx_buf_value) << '\n';
    // std::cout << "Result reject: " << is_reject_result(rx_buf_value) << '\n';


    // // Write assoication abort
    // std::cout << "Writing ABRT" << '\n';
    // write_association_abort(handle, ctx, Undefined);


    /*


    // Read PRST - configuration report
    std::cout << "Reading PRST - configuration report" << '\n';
    auto rx_buf = usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);
    if (!rx_buf.has_value()) {
        cleanup(handle, ctx);
        return 1;
    }
    auto rx_buf_value = rx_buf.value();
    std::cout << "Configuration Report Payload: " << rx_buf_value.size() << " bytes " << '\n';
    print_payload_as_hexstring(rx_buf.value());

    auto prst_result = PrstApdu::from_bytes(rx_buf_value);

    if (!prst_result.has_value()) {
        std::cerr << "Failed to parse configuration report packet" << '\n';
        cleanup(handle, ctx);
        return 1;
    }

    const PrstApdu &configReport = prst_result.value();
    configReport.print();


    // Write PRST - configuration report response
    std::cout << "Writing PRST - configuration report response" << '\n';

    PrstApdu configReportResponse = create_config_report_response_accepted_config(prst_result.value());

    configReportResponse.print();

    auto resp_opt = configReportResponse.to_bytes();
    if (!resp_opt.has_value()) {
        std::cerr << "Failed to serialize configuration report response" << '\n';
        cleanup(handle, ctx);
        exit(1);
    }

    print_payload_as_hexstring(resp_opt.value());

    usb_write(handle, ctx, resp_opt.value());


    // Get argument simple (01 03)
    // Object handle: 0
    std::cout << "Writing GET VALUES request for handle 0" << '\n';
    auto get_values_for_handle_06 = create_get_values_request_for_handle(666, 0);
    auto get_values_for_handle_06_opt = get_values_for_handle_06.to_bytes();
    usb_write(handle, ctx, get_values_for_handle_06_opt.value());
    print_payload_as_hexstring(get_values_for_handle_06_opt.value());
    get_values_for_handle_06.print();


    // Read response from device
    std::cout << "Reading response from device" << '\n';

    rx_buf = usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);
    if (!rx_buf.has_value()) {
        cleanup(handle, ctx);
        return 1;
    }
    rx_buf_value = rx_buf.value();
    std::cout << "Received response from device: " << rx_buf_value.size() << " bytes" << '\n';
    print_payload_as_hexstring(rx_buf_value);
    std::cout << "Result valid: " << is_result_valid(rx_buf_value) << '\n';
    std::cout << "Result error: " << is_error_result(rx_buf_value) << '\n';
    std::cout << "Result reject: " << is_reject_result(rx_buf_value) << '\n';




    // Get segment info from agent / device
    std::cout << "Writing GET-SEGMENT-INFO request" << '\n';

    auto action_seg_get_request = create_action_seg_get(1234, 5);
    auto action_seg_get_request_bytes_opt = action_seg_get_request.to_bytes();
    usb_write(handle, ctx, action_seg_get_request_bytes_opt.value());
    print_payload_as_hexstring(action_seg_get_request_bytes_opt.value());
    action_seg_get_request.print();


    // Read response from device
    std::cout << "Reading response from device" << '\n';

    rx_buf = usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);
    if (!rx_buf.has_value()) {
        cleanup(handle, ctx);
        return 1;
    }
    rx_buf_value = rx_buf.value();
    print_payload_as_hexstring(rx_buf_value);
    std::cout << "Result valid: " << is_result_valid(rx_buf_value) << '\n';
    std::cout << "Result error: " << is_error_result(rx_buf_value) << '\n';
    std::cout << "Result reject: " << is_reject_result(rx_buf_value) << '\n';




    // Trigger segment transfer from agent / device
    std::cout << "Writing TRIG-SEGMENT-DATA-XFER request" << '\n';

    auto action_seg_trig_xfer_request = create_action_seg_trig_xfer(1234, 5);
    auto action_seg_trig_xfer_request_bytes_opt = action_seg_trig_xfer_request.to_bytes();
    usb_write(handle, ctx, action_seg_trig_xfer_request_bytes_opt.value());
    print_payload_as_hexstring(action_seg_trig_xfer_request_bytes_opt.value());
    action_seg_trig_xfer_request.print();


    // Read response from device
    std::cout << "Reading response from device" << '\n';

    rx_buf = usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);
    if (!rx_buf.has_value()) {
        cleanup(handle, ctx);
        return 1;
    }
    rx_buf_value = rx_buf.value();
    print_payload_as_hexstring(rx_buf_value);
    std::cout << "Result valid: " << is_result_valid(rx_buf_value) << '\n';
    std::cout << "Result error: " << is_error_result(rx_buf_value) << '\n';
    std::cout << "Result reject: " << is_reject_result(rx_buf_value) << '\n';


    // Read response from device
    std::cout << "Reading response from device" << '\n';

    rx_buf = usb_read(handle, ctx, 512, DEVICE_COMM_TIMEOUT_MS);
    if (!rx_buf.has_value()) {
        cleanup(handle, ctx);
        return 1;
    }
    rx_buf_value = rx_buf.value();
    print_payload_as_hexstring(rx_buf_value);
    std::cout << "Result valid: " << is_result_valid(rx_buf_value) << '\n';
    std::cout << "Result error: " << is_error_result(rx_buf_value) << '\n';
    std::cout << "Result reject: " << is_reject_result(rx_buf_value) << '\n';


*/

    write_measurements_to_file();

    // F. Disconnect and cleanup USB
    libusb_helpers::cleanup(handle, ctx);

    std::cout << "Done" << '\n';

    return EXIT_SUCCESS;
}
