module;

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

export module PHD_10417;

import PHD_20601;

export namespace PHD_10417 {
    PHD_20601::AareApdu create_association_response(const std::vector<std::uint8_t> &system_id, PHD_20601::AssociateResult result) {

        PHD_20601::AareApdu response{};

        response.associate_result = result;
        response.phd.system_id = system_id;

        // TODO: consider as default values in constructor
        response.data_proto_id = PHD_20601::DataProtoId::DataProtoId20601;
        response.phd.protocol_version = PHD_20601::ProtocolVersion::Version1;
        response.phd.encoding_rules.set(static_cast<size_t>(PHD_20601::EncodingRule::Mder));
        response.phd.nomenclature_version = PHD_20601::NomenclatureVersion::Version1;
        response.phd.config_id = PHD_20601::ConfigId::ManagerConfigResponse;

        return response;
    }


    PHD_20601::PrstApdu create_config_report_response_accepted_config(const PHD_20601::PrstApdu & prst_result) {

        auto configReportResponse = PHD_20601::PrstApdu{};

        configReportResponse.data_apdu = PHD_20601::DataApdu{};
        configReportResponse.data_apdu.invoke_id = prst_result.data_apdu.invoke_id;
        configReportResponse.data_apdu.message = PHD_20601::RorsCmipConfirmedEventReport;
        configReportResponse.data_apdu.event_type = prst_result.data_apdu.event_type;
        configReportResponse.data_apdu.current_time = prst_result.data_apdu.event_time;
        configReportResponse.data_apdu.config_report_rsp.config_report_id = static_cast<PHD_20601::ConfigId>(prst_result.data_apdu.config_report.config_report_id);
        configReportResponse.data_apdu.config_report_rsp.config_result = PHD_20601::AcceptedConfig;

        return configReportResponse;
    }

    PHD_20601::PrstApdu create_get_all_mds_attrs_request(std::uint16_t invoke_id) {

        auto get_all_mds_attrs_request = PHD_20601::PrstApdu{};

        get_all_mds_attrs_request.data_apdu = PHD_20601::DataApdu{};
        get_all_mds_attrs_request.data_apdu.invoke_id = invoke_id;
        get_all_mds_attrs_request.data_apdu.message = PHD_20601::RoivCmipGet;
        get_all_mds_attrs_request.data_apdu.obj_handle = 0;

        return get_all_mds_attrs_request;
    }

    PHD_20601::PrstApdu create_action_seg_get(std::uint16_t invoke_id, std::uint16_t handle) {

        auto get_values_request = PHD_20601::PrstApdu{};

        get_values_request.data_apdu = PHD_20601::DataApdu{};
        get_values_request.data_apdu.invoke_id = invoke_id;
        get_values_request.data_apdu.message = PHD_20601::RoivCmipConfirmedAction;
        get_values_request.data_apdu.obj_handle = handle;
        get_values_request.data_apdu.action_type = PHD_20601::ActionType::MDC_ACT_SEG_GET;

        return get_values_request;
    }


    PHD_20601::PrstApdu create_action_seg_trig_xfer(std::uint16_t invoke_id, std::uint16_t handle) {

        auto get_values_request = PHD_20601::PrstApdu{};

        get_values_request.data_apdu = PHD_20601::DataApdu{};
        get_values_request.data_apdu.invoke_id = invoke_id;
        get_values_request.data_apdu.message = PHD_20601::RoivCmipConfirmedAction;
        get_values_request.data_apdu.obj_handle = handle;
        get_values_request.data_apdu.action_type = PHD_20601::ActionType::MDC_ACT_SEG_TRIG_XFER;

        return get_values_request;
    }

    PHD_20601::PrstApdu create_get_values_request_for_handle(std::uint16_t invoke_id, std::uint16_t handle) {

        auto get_values_request = PHD_20601::PrstApdu{};

        get_values_request.data_apdu = PHD_20601::DataApdu{};
        get_values_request.data_apdu.invoke_id = invoke_id;
        get_values_request.data_apdu.message = PHD_20601::RoivCmipGet;
        get_values_request.data_apdu.obj_handle = handle;

        return get_values_request;
    }

    namespace validators {
        // Validators
        bool has_valid_association_version(const PHD_20601::AarqApdu& aarq_apdu) {
            return (aarq_apdu.association_version == PHD_20601::AssociationVersion::Version1);
        }

        bool has_valid_data_proto_id(const PHD_20601::AarqApdu& aarq_apdu) {
            return (aarq_apdu.data_proto_id == PHD_20601::DataProtoId::DataProtoId20601);
        }

        bool has_valid_protocol_version(const PHD_20601::AarqApdu& aarq_apdu) {
            return (aarq_apdu.phd.protocol_version == PHD_20601::ProtocolVersion::Version1);
        }

        bool has_valid_encoding_rules(const PHD_20601::AarqApdu& aarq_apdu) {
            return (aarq_apdu.phd.encoding_rules.test(static_cast<std::size_t>(PHD_20601::EncodingRule::Mder)));
        }

        bool has_valid_nomenclature_version(const PHD_20601::AarqApdu& aarq_apdu) {
            return (aarq_apdu.phd.nomenclature_version == PHD_20601::NomenclatureVersion::Version1);
        }

        bool has_valid_functional_units(const PHD_20601::AarqApdu& aarq_apdu) {
            return ((!aarq_apdu.phd.functional_units.test(static_cast<std::size_t>(PHD_20601::FunctionalUnit::Unidirectional))) &&
                (!aarq_apdu.phd.functional_units.test(static_cast<std::size_t>(PHD_20601::FunctionalUnit::HaveTestCap))));
        }

        bool has_valid_system_type(const PHD_20601::AarqApdu& aarq_apdu) {
            return (aarq_apdu.phd.system_type == PHD_20601::SystemType::Agent);
        }

        bool has_valid_data_req_modes(const PHD_20601::AarqApdu& aarq_apdu) {
            return (aarq_apdu.phd.data_req_mode_capab.mode_flags.test(static_cast<std::size_t>(PHD_20601::DataReqModeFlag::SupportInitAgent)));
        }

        bool has_valid_data_req_mode_count(const PHD_20601::AarqApdu& aarq_apdu) {
            return ((aarq_apdu.phd.data_req_mode_capab.init_agent_count == 1) && (aarq_apdu.phd.data_req_mode_capab.init_manager_count == 0));
        }
    }
}



