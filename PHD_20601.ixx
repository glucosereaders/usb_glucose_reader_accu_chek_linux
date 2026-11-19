// Support IDO/IEEE 11073-20601:2008 (and 2010?)

module;

#include <bitset>
#include <cmath>
#include <cstdint>
#include <format>
#include <iomanip>
#include <iostream>
#include <ostream>
#include <vector>

export module PHD_20601;

export namespace PHD_20601 {
    namespace helpers {
        std::uint8_t reverse_bits(std::uint8_t bits) {
            std::uint8_t reversed_bits = 0;
            for (int i = 0; i < 8; i++) {
                reversed_bits = (reversed_bits << 1) | (bits & 1);
                bits >>= 1;
            }
            return reversed_bits;
        }

        std::uint16_t reverse_bits(std::uint16_t bits) {
            std::uint16_t reversed_bits = 0;
            for (int i = 0; i < 16; i++) {
                reversed_bits = (reversed_bits << 1) | (bits & 1);
                bits >>= 1;
            }
            return reversed_bits;
        }

        std::string vector_to_hex(std::span<const std::uint8_t> buffer) {
            std::stringstream ss;
            ss << std::hex << std::uppercase << std::setfill('0');
            for (std::uint8_t byte: buffer) {
                ss << std::setw(2) << static_cast<unsigned int>(byte) << " ";
            }
            return ss.str();
        }

        std::string uint32_to_binary(std::uint32_t value) {
            std::stringstream ss;
            ss << std::bitset<32>(value);
            return ss.str();
        }

        std::string uint32_to_hex(std::uint32_t value) {
            std::stringstream ss;
            ss << "0x" << std::hex << std::uppercase << std::setfill('0') << std::setw(8) << value;
            return ss.str();
        }

        inline int bcd_to_int(uint8_t bcd) {
            return ((bcd >> 4) * 10) + (bcd & 0x0F);
        }

        // Converts an IEEE 11073 16-bit SFLOAT to a standard C++ float
        float sfloat_to_float(uint16_t sfloat_raw) {
            // 1. Extract the 4-bit signed exponent (bits 12-15)
            int16_t exponent = sfloat_raw >> 12;
            if (exponent > 7) {
                exponent -= 16; // Sign-extend 4-bit to 16-bit signed integer
            }

            // 2. Extract the 12-bit signed mantissa (bits 0-11)
            int16_t mantissa = sfloat_raw & 0x0FFF;

            // Check for IEEE 11073-20601 Special Values
            if (mantissa == 0x07FF) return std::numeric_limits<float>::quiet_NaN();
            if (mantissa == 0x07FE) return std::numeric_limits<float>::quiet_NaN(); // NNoS
            if (mantissa == 0x07FD) return std::numeric_limits<float>::infinity();
            if (mantissa == 0x0800) return 0.0f; // Explicitly defined as 0
            if (mantissa == 0x0801) return -std::numeric_limits<float>::infinity(); // Out of bounds negative

            // Sign-extend 12-bit mantissa to 16-bit signed integer
            if (mantissa > 0x07FF) {
                mantissa -= 4096;
            }

            // 3. Compute the final floating-point value: mantissa * 10^exponent
            return static_cast<float>(mantissa) * std::pow(10.0f, static_cast<float>(exponent));
        }
    }


    enum class AssociationVersion : std::uint32_t {
        Version1 = 0x80000000 // Bit 0 is set to 1 in BITS-32, decimal value = 2147483648
    };

    enum class ApduType : std::uint8_t {
        AssociationRequest = 0xE2,
        AssociationResponse = 0xE3,
        AssociationReleaseRequest = 0xE4,
        AssociationReleaseResponse = 0xE5,
        AssociationAbort = 0xE6,
        PresentationAPDU = 0xE7
    };


    enum class DataProtoId : std::uint16_t {
        DataProtoIdEmpty = 0,
        DataProtoId20601 = 20601,
        DataProtoIdExternal = 65535
    };

    enum class ProtocolVersion : std::uint32_t {
        Version1 = 0x80000000, // Bit 0 is set to 1 in BITS-32, decimal value = 2147483648
        Version2 = 0x40000000, // Bit 1 is set to 1 in BITS-32, decimal value = 1073741824
        Version3 = 0x20000000, // Bit 2 is set to 1 in BITS-32, decimal value = 536870912
        Version4 = 0x10000000 // Bit 3 is set to 1 in BITS-32, decimal value = 268435456
    };

    enum class EncodingRule : std::uint8_t {
        Mder,
        Xer,
        Per
    };

    enum class NomenclatureVersion : std::uint32_t {
        Version1 = 0x80000000, // Bit 0 is set to 1 in BITS-32, decimal value = 2147483648
        Version2 = 0x40000000, // Bit 1 is set to 1 in BITS-32, decimal value = 1073741824
        Version3 = 0x20000000 // Bit 2 is set to 1 in BITS-32, decimal value = 536870912
    };

    enum class FunctionalUnit : std::uint8_t {
        Unidirectional, // Reserved for future use?
        HaveTestCap,
        CreateTestAssoc
    };

    enum class DataReqModeFlag : std::uint16_t {
        SupportInitManager = 8,
        SupportPersonId = 11,
        SupportInitAgent = 15
    };

    enum class SystemType : std::uint32_t {
        Manager = 0x80000000,
        Agent = 0x00800000
    };

    enum class ConfigId : std::uint16_t {
        ManagerConfigResponse = 0,
        StandardConfigStart = 1,
        StandardConfigEnd = 16383,
        ExtendedConfigStart = 16384,
        ExtendedConfigEnd = 32767,
        ReservedStart = 32768,
        ReservedEnd = 65535
    };

    struct DataReqModeCapab {
        std::bitset<16> mode_flags{0};
        std::uint8_t init_agent_count{0};
        std::uint8_t init_manager_count{0};

        void print() const {
            std::cout << "- Data Req Mode Flags: " << mode_flags.to_string() << '\n';
            std::cout << "- Data Req Init Agent Count: " << static_cast<int>(init_agent_count) <<
                    '\n';
            std::cout << "- Data Req Init Manager Count: " << static_cast<int>(init_manager_count) <<
                    '\n';
        }
    };

    enum class AttributeId : std::uint16_t {
        MDC_ATTR_ID_MODEL = 2344,
        MDC_ATTR_ID_PROD_SPECN = 2349,
        MDC_ATTR_ID_TYPE = 2351,
        MDC_ATTR_METRIC_STORE_CAPAC_CNT = 2369,
        MDC_ATTR_METRIC_STORE_SAMPLE_ALG = 2371,
        MDC_ATTR_METRIC_STORE_USAGE_CNT = 2372,
        MDC_ATTR_NUM_SEG = 2385,
        MDC_ATTR_OP_STAT = 2387,
        MDC_ATTR_SYS_ID = 2436,
        MDC_ATTR_TIME_ABS = 2439,
        MDC_ATTR_UNIT_CODE = 2454,
        MDC_ATTR_DEV_CONFIG_ID = 2628,
        MDC_ATTR_MDS_TIME_INFO = 2629,
        MDC_ATTR_METRIC_SPEC_SMALL = 2630,
        MDC_ATTR_REG_CERT_DATA_LIST = 2635,
        MDC_ATTR_PM_STORE_CAPAB = 2637,
        MDC_ATTR_ATTRIBUTE_VAL_MAP = 2645,
        MDC_ATTR_PM_STORE_LABEL_STRING = 2647,
        MDC_ATTR_SYS_TYPE_SPEC_LIST = 2650,
        MDC_ATTR_CLEAR_TIMEOUT = 2659
    };

    enum class PartitionCode : std::uint16_t {
        MDC_PART_SCADA = 2,
        MDC_PART_PHD_DM = 128
    };

    enum class TermCodeId : std::uint16_t {
        MDC_CONC_GLU_CONTROL = 29136,
        MDC_BASE_EXCESS_FLUID_EXTRACELLULAR = 29144,
        MDC_CONC_GLU_UNDETERMINED_PLASMA = 29296
    };

    enum class ObjectClass : std::uint16_t {
        MDC_MOC_VMO_METRIC_ENUM = 5,
        MDC_MOC_VMO_METRIC_NU = 6,
        MDC_MOC_VMO_VMS_MDS_SIMP = 37,
        MOC_MOC_VMO_PMSTORE = 61
    };

    struct AVA_Type {
        std::uint16_t id{};
        std::vector<std::uint8_t> value{};

        void print() const {
            std::cout << "AVA Type:" << '\n';
            std::cout << "- Id: " << id << " - " << attr_id_name() << '\n';
            std::cout << "- Value: ";
            for (std::uint8_t byte: value) {
                std::cout << std::hex << std::uppercase << std::setfill('0') << std::setw(2) << static_cast<int>(byte)
                        << " ";
            }
            std::cout << std::dec << '\n';
        }

        std::string attr_id_name() const {
            switch (static_cast<AttributeId>(id)) {
                case AttributeId::MDC_ATTR_ID_TYPE:
                    return "MDC_ATTR_ID_TYPE";
                case AttributeId::MDC_ATTR_METRIC_STORE_CAPAC_CNT:
                    return "MDC_ATTR_METRIC_STORE_CAPAC_CNT";
                case AttributeId::MDC_ATTR_METRIC_STORE_SAMPLE_ALG:
                    return "MDC_ATTR_METRIC_STORE_SAMPLE_ALG";
                case AttributeId::MDC_ATTR_METRIC_STORE_USAGE_CNT:
                    return "MDC_ATTR_METRIC_STORE_USAGE_CNT";
                case AttributeId::MDC_ATTR_NUM_SEG:
                    return "MDC_ATTR_NUM_SEG";
                case AttributeId::MDC_ATTR_OP_STAT:
                    return "MDC_ATTR_OP_STAT";
                case AttributeId::MDC_ATTR_UNIT_CODE:
                    return "MDC_ATTR_UNIT_CODE";
                case AttributeId::MDC_ATTR_METRIC_SPEC_SMALL:
                    return "MDC_ATTR_METRIC_SPEC_SMALL";
                case AttributeId::MDC_ATTR_PM_STORE_CAPAB:
                    return "MDC_ATTR_PM_STORE_CAPAB";
                case AttributeId::MDC_ATTR_ATTRIBUTE_VAL_MAP:
                    return "MDC_ATTR_ATTRIBUTE_VAL_MAP";
                case AttributeId::MDC_ATTR_PM_STORE_LABEL_STRING:
                    return "MDC_ATTR_PM_STORE_LABEL_STRING";
                case AttributeId::MDC_ATTR_CLEAR_TIMEOUT:
                    return "MDC_ATTR_CLEAR_TIMEOUT";
                case AttributeId::MDC_ATTR_ID_MODEL:
                    return "MDC_ATTR_ID_MODEL";
                case AttributeId::MDC_ATTR_SYS_ID:
                    return "MDC_ATTR_SYS_ID";
                case AttributeId::MDC_ATTR_DEV_CONFIG_ID:
                    return "MDC_ATTR_DEV_CONFIG_ID";
                case AttributeId::MDC_ATTR_ID_PROD_SPECN:
                    return "MDC_ATTR_ID_PROD_SPECN";
                case AttributeId::MDC_ATTR_MDS_TIME_INFO:
                    return "MDC_ATTR_MDS_TIME_INFO";
                case AttributeId::MDC_ATTR_REG_CERT_DATA_LIST:
                    return "MDC_ATTR_REG_CERT_DATA_LIST";
                case AttributeId::MDC_ATTR_SYS_TYPE_SPEC_LIST:
                    return "MDC_ATTR_SYS_TYPE_SPEC_LIST";
                case AttributeId::MDC_ATTR_TIME_ABS:
                    return "MDC_ATTR_TIME_ABS";
                default:
                    return "Unknown";
            }
        }
    };

    enum DataApduMessage : std::uint16_t {
        RoivCmipEventReport = 0x0100,
        RoivCmipConfirmedEventReport = 0x0101,
        RoivCmipGet = 0x0103,
        RoivCmipSet = 0x0104,
        RoivCmipConfirmedSet = 0x0105,
        RoivCmipAction = 0x0106,
        RoivCmipConfirmedAction = 0x0107,
        RorsCmipConfirmedEventReport = 0x0201,
        RorsCmipGet = 0x0203,
        RorsCmipConfirmedSet = 0x0205,
        RorsCmipConfirmedAction = 0x0207,
        Roer = 0x0300,
        Rorj = 0x0400
    };

    struct ConfigObject {
        std::uint16_t object_class{};
        std::uint16_t object_handle{};
        std::vector<AVA_Type> attribute_list{};

        void print() const {
            std::cout << "Config object: " << '\n';
            std::cout << "- Object class: " << object_class << " " << object_class_name() << '\n';
            std::cout << "- Object handle: " << object_handle << '\n';
            std::cout << "- Attribute list: " << attribute_list.size() << '\n';
            for (const auto &attribute: attribute_list) {
                attribute.print();
            }
        }

        [[nodiscard]] std::string object_class_name() const {
            switch (static_cast<ObjectClass>(object_class)) {
                case ObjectClass::MDC_MOC_VMO_METRIC_ENUM:
                    return "MDC_MOC_VMO_METRIC_ENUM";
                case ObjectClass::MDC_MOC_VMO_METRIC_NU:
                    return "MDC_MOC_VMO_METRIC_NU";
                case ObjectClass::MOC_MOC_VMO_PMSTORE:
                    return "MOC_MOC_VMO_PMSTORE";
                case ObjectClass::MDC_MOC_VMO_VMS_MDS_SIMP:
                    return "MDC_MOC_VMO_VMS_MDS_SIMP";
                default:
                    return "Unknown";
            }
        }
    };

    enum class EventType : std::uint16_t {
        MDC_NOTI_CONFIG = 3356,
        MDC_NOTI_SEGMENT_DATA = 3361
    };

    enum ConfigResult : std::uint16_t {
        AcceptedConfig,
        UnsupportedConfig,
        StandardConfigUnknown
    };

    struct ConfigReport {
        ConfigId config_report_id{};
        std::vector<ConfigObject> config_objects{};

        void print() const {
            std::cout << "Config report: " << '\n';
            std::cout << "- Config report id: " << static_cast<int>(config_report_id) << '\n';
            std::cout << "- Config objects: " << config_objects.size() << '\n';
            for (const auto &config_object: config_objects) {
                config_object.print();
            }
        }
    };

    struct ConfigReportRsp {
        ConfigId config_report_id{};
        ConfigResult config_result{};

        void print() const {
            std::cout << "Config report response: " << '\n';
            std::cout << "- Config id: " << static_cast<int>(config_report_id) << '\n';
            std::cout << "- Config result: " << config_result << '\n';
        }
    };

    enum class ConfigObjectClass : std::uint8_t {
        MDC_MOC_VMO_METRIC_NU = 6
    };

    enum class UnitCode : std::uint16_t {
        MDC_DIM_MILLI_G_PER_DL = 2130
    };

    enum class AssociateResult : std::uint16_t {
        Accepted,
        RejectedPermanent,
        RejectedTransient,
        AcceptedUnknownConfig,
        RejectedNoCommonProtocol,
        RejectedNoCommonParameter,
        RejectedUnknown,
        RejectedUnauthorized,
        RejectedUnsupportedAssocVersion
    };

    // Association version is implied to be 1 (11073-20601:2008)
    // Data proto ID is implied to be 20601
    // Data proto info is therefore a PhdAssociationInformation structure
    // Protocol version is 1 (otherwise message makes no sense for this assoc version)

    struct PhdAssociationInformation {
        ProtocolVersion protocol_version{};

        std::bitset<3> encoding_rules{};

        NomenclatureVersion nomenclature_version{};

        std::bitset<3> functional_units{};

        SystemType system_type{};

        std::vector<std::uint8_t> system_id{};

        ConfigId config_id;

        DataReqModeCapab data_req_mode_capab{};

        std::vector<AVA_Type> option_list{};

        void print() const {
            std::cout << "Phd Association Information:" << '\n';
            std::cout << "- Protocol Version: " << helpers::uint32_to_hex(static_cast<std::uint32_t>(protocol_version))
                    <<
                    '\n';
            std::cout << "- Encoding Rules: " << encoding_rules.to_string() << '\n';
            std::cout << "- Nomenclature Version: " << helpers::uint32_to_hex(
                static_cast<std::uint32_t>(nomenclature_version)) << '\n';
            std::cout << "- Functional Units: " << functional_units.to_string() << '\n';
            std::cout << "- System Type: " << ((system_type == SystemType::Manager) ? "Manager" : "Agent") <<
                    std::noboolalpha << '\n';
            std::cout << "- System Id: " << helpers::vector_to_hex(system_id) << '\n';
            std::cout << "- Config Id: " << static_cast<std::uint16_t>(config_id) << '\n';
            data_req_mode_capab.print();
            std::cout << "- Option List: count = " << option_list.size() << '\n';
        }

        [[nodiscard]] std::vector<std::uint8_t> to_bytes() const {
            // PhdAssociationInformation => SEQUENCE

            std::vector<std::uint8_t> bytes{};

            //auto length = 20 + (system_id.size()) + 10 + (option_list.size() * 3);
            // bytes.push_back(length);

            // Set ProtocolVersion
            // BITS-32
            bytes.push_back(static_cast<uint8_t>(static_cast<uint32_t>(protocol_version) >> 24));
            bytes.push_back(static_cast<uint8_t>(static_cast<uint32_t>(protocol_version) >> 16));
            bytes.push_back(static_cast<uint8_t>(static_cast<uint32_t>(protocol_version) >> 8));
            bytes.push_back(static_cast<uint8_t>(static_cast<uint32_t>(protocol_version) & 0XFF));

            // encoding rules (MDER assumed?)
            auto enc_hi = helpers::reverse_bits(static_cast<uint8_t>(encoding_rules.to_ulong()));
            bytes.push_back(enc_hi);
            bytes.push_back(0x00);

            // nomenclatureVersion
            // assumed version 1 supported ?
            bytes.push_back(0x80);
            bytes.push_back(0x00);
            bytes.push_back(0x00);
            bytes.push_back(0x00);

            // functionalUnits
            // assumed 000 - todo: check and convert
            // Consider test association flag...
            bytes.push_back(0x00);
            bytes.push_back(0x00);
            bytes.push_back(0x00);
            bytes.push_back(0x00);

            // systemType
            // assumed manager ? - todo: check and convert
            bytes.push_back(0x80);
            bytes.push_back(0x00);
            bytes.push_back(0x00);
            bytes.push_back(0x00);

            // system-id length
            bytes.push_back(0x00); // assuming length < 256. check assumption
            bytes.push_back(system_id.size());

            // system.id value
            bytes.insert(bytes.end(),
                         std::make_move_iterator(system_id.begin()),
                         std::make_move_iterator(system_id.end()));

            // configId
            bytes.push_back(0x00); // assuming configId == 0 (< 255) TODO: check and convert
            bytes.push_back(static_cast<std::uint8_t>(config_id));

            // data-req-mode-capab
            // assuming 4x0 byte
            bytes.push_back(0x00);
            bytes.push_back(0x00);
            bytes.push_back(0x00);
            bytes.push_back(0x00);

            // option-list
            // assuming empty list
            // count = 0
            bytes.push_back(0x00);
            bytes.push_back(0x00);

            // length = 0
            bytes.push_back(0x00);
            bytes.push_back(0x00);

            return bytes;
        }
    };

    struct AarqApdu {
        AssociationVersion association_version{};

        DataProtoId data_proto_id{};

        // Assumes supporting only data-proto-id = 20601
        PhdAssociationInformation phd;

        void print() const {
            std::cout << "AARQ APDU:" << '\n';
            std::cout << "- Association Version: " << helpers::uint32_to_hex(static_cast<uint32_t>(association_version))
                    <<
                    '\n';
            std::cout << "- Data Proto Id: : " << static_cast<std::uint16_t>(DataProtoId::DataProtoId20601) << '\n';
            phd.print();
        }

        [[nodiscard]] static std::optional<AarqApdu> from_bytes(std::span<const std::uint8_t> buffer) {
            // Check packet / buffer length
            // if (buffer.size() < 4) {
            //     return std::nullopt;
            // }

            // Expectng CHOICE
            // Tag - INT-U16
            // Length - INT-U16
            // Encoding OCTETs

            // Check APDU CHOICE type tag
            // Expecting 0200
            // if (buffer[0] != 0xe2 || buffer[1] != 0x00) {
            //     std::cerr << "Invalid packet type: " << std::hex << std::uppercase << std::setfill('0') << std::setw(2) <<
            //             static_cast<unsigned int>(buffer[0]) << std::setw(2) << static_cast<unsigned int>(buffer[1]) <<
            //             std::dec << '\n';
            //     return std::nullopt;
            // }

            // Check APDU CHOICE length (bytes)
            // std::uint16_t apdu_length = buffer[2] << 8 | buffer[3];
            //
            // if (apdu_length + 4 != buffer.size()) {
            //     std::cerr << "APDU length is invalid. Expected: " << buffer.size() - 4 << " Actual: " << apdu_length <<
            //             '\n';
            //     return std::nullopt;
            // }

            // AARQ CHOICE - encoding should follow

            AarqApdu apdu{};

            // Expecting AarqApdu SEQUENCE

            // AssociationVersion
            // Expecting BITS-32, bit 0 is set for version 1
            // if (buffer[4] != 0x80 || buffer[5] != 0x00 || buffer[6] != 0x00 || buffer[7] != 0x00) {
            //     std::cerr << "Association version not supported" << '\n';
            //     return std::nullopt;
            // }
            apdu.association_version = AssociationVersion::Version1;

            // DataProtoList
            // Expected SEQUENCE OF DataProto with count = 1 and length = remainder of buffer
            std::uint16_t data_proto_list_count = buffer[8] << 8 | buffer[9];

            // DataProtoList count
            // Expecting INT-U16
            if (data_proto_list_count != 1) {
                std::cerr << "Data protocol list count not supported: " << data_proto_list_count << '\n';
                return std::nullopt;
            }


            // DataProtoList length (bytes)
            // Expecting INT-U16
            std::uint16_t data_proto_list_length = buffer[10] << 8 | buffer[11];

            // Expecting length of list = remainder of buffer
            if (data_proto_list_length != buffer.size() - 12) {
                std::cerr << "Data protocol list length is invalid. Expected: " << buffer.size() - 12 << " Actual: " <<
                        data_proto_list_length << '\n';
                return std::nullopt;
            }

            // DataProto
            // Expect one instance, with data_proto_id = 20601

            // data-proto-id INT-U16
            std::uint16_t data_proto_id_val = buffer[12] << 8 | buffer[13];

            // if (data_proto_id_val != static_cast<std::uint16_t>(DataProtoId::DataProtoId20601)) {
            //     std::cerr << "Data protocol ID not supported: " << data_proto_id_val << '\n';
            //     return std::nullopt;
            // }

            apdu.data_proto_id = static_cast<DataProtoId>(data_proto_id_val);

            // data-proto-info ANY DEFINED BY data-proto-id
            // Expecting INT-U16 length of ANY DEFINED BY type (length of bytes of encoded value)
            // Expecting data-proto-info is PhdAssociationInformation

            // data-proto-info-length / length of PhdAssociationInformation sequence
            std::uint16_t data_proto_info_length = buffer[14] << 8 | buffer[15];

            // Expecting length of info = remainder of buffer
            if (data_proto_info_length != buffer.size() - 16) {
                std::cerr << "Data protocol length is invalid. Expected: " << buffer.size() - 16 << " Actual: " <<
                        data_proto_info_length << '\n';
                return std::nullopt;
            }


            // PhdAssociationInformation => SEQUENCE

            // ProtocolVersion
            // BITS-32, bit 0 is set for version 1

            // TODO: change to uint32_t and compare with ProtocolVersion::ProtocolVersion1
            // std::string data_proto_info_protocol_version;
            // data_proto_info_protocol_version += std::bitset<8>(buffer[16]).to_string();
            // data_proto_info_protocol_version += std::bitset<8>(buffer[17]).to_string();
            // data_proto_info_protocol_version += std::bitset<8>(buffer[18]).to_string();
            // data_proto_info_protocol_version += std::bitset<8>(buffer[19]).to_string();
            //
            // if (buffer[16] != 0x80 || buffer[17] != 0x00 || buffer[18] != 0x00 || buffer[19] != 0x00) {
            //     std::cerr << "Data protocol version not supported: " << data_proto_info_protocol_version << '\n';
            //     return std::nullopt;
            // }

            apdu.phd.protocol_version = ProtocolVersion::Version1;

            // EncodingRules
            // BITS-16, only 3 MSBs are used

            std::uint8_t first = buffer[20];
            std::uint8_t second = buffer[21];

            // // Ensure lower 5 bits are 0 on first byte
            // if ((first & 0x1F) != 0) {
            //     std::cerr << "Encoding rules not supported: " << std::hex << std::uppercase << std::setfill('0') <<
            //             std::setw(2) << static_cast<unsigned int>(first) << std::setw(2) << static_cast<unsigned int>(
            //                 second) << std::dec << '\n';
            //     return std::nullopt;
            // }
            //
            // // Ensure all bits are 0 on second byte
            // if (second != 0) {
            //     std::cerr << "Encoding rules not supported. Second byte of encoding rules is not 0" << '\n';
            //     return std::nullopt;
            // }


            // reverse bits to get 3 MSBs in order bitset can index using enum class EncodingRules
            apdu.phd.encoding_rules = helpers::reverse_bits(first);

            // NomenclatureVersion
            // BITS-32, bit 0 is set for version 1
            // if (buffer[22] != 0x80 || buffer[23] != 0x00 || buffer[24] != 0x00 || buffer[25] != 0x00) {
            //     std::string nomenclature_version_str;
            //     nomenclature_version_str += std::bitset<8>(buffer[22]).to_string();
            //     nomenclature_version_str += std::bitset<8>(buffer[23]).to_string();
            //     nomenclature_version_str += std::bitset<8>(buffer[24]).to_string();
            //     nomenclature_version_str += std::bitset<8>(buffer[25]).to_string();
            //     std::cerr << "Nomenclature version not supported: " << nomenclature_version_str << '\n';
            //     return std::nullopt;
            // }
            std::uint32_t nomenclature_version = buffer[22] << 24 | buffer[23] << 16 | buffer[24] << 8 | buffer[25];
            apdu.phd.nomenclature_version = static_cast<NomenclatureVersion>(nomenclature_version);

            // FunctionalUnits
            // BITS-32, only 3 MSBs are used

            // std::string functional_units;
            // functional_units += std::bitset<8>(buffer[26]).to_string();
            // functional_units += std::bitset<8>(buffer[27]).to_string();
            // functional_units += std::bitset<8>(buffer[28]).to_string();
            // functional_units += std::bitset<8>(buffer[29]).to_string();
            //
            // if ((buffer[26] & 0x1F != 0) && buffer[27] != 0x00 && buffer[28] != 0x00 && buffer[29] != 0x00) {
            //     std::cerr << "Functional units not supported: " << functional_units << '\n';
            //     return std::nullopt;
            // }

            apdu.phd.functional_units = helpers::reverse_bits(buffer[26]);
            // ignores remaining bytes completely - no point in validating?


            // SystemType
            // BITS-32, only MSB of first and second byte are used
            // Expecting system-type = sys-type-agent / 0x00800000
            // std::string system_type;
            // system_type += std::bitset<8>(buffer[30]).to_string();
            // system_type += std::bitset<8>(buffer[31]).to_string();
            // system_type += std::bitset<8>(buffer[32]).to_string();
            // system_type += std::bitset<8>(buffer[33]).to_string();
            //
            // if (buffer[30] != 0x00 || buffer[31] != 0x80 || buffer[32] != 0x00 || buffer[33] != 0x00) {
            //     std::cerr << "System type not supported: " << system_type << '\n';
            //     return std::nullopt;
            // }
            std::uint32_t system_type = buffer[30] << 24 | buffer[31] << 16 | buffer[32] << 8 | buffer[34];
            apdu.phd.system_type = static_cast<SystemType>(system_type);


            // SystemId
            // OCTET STRING
            // Expecting 16 bit encoding length then system id bytes
            std::uint16_t system_id_length = (static_cast<std::uint16_t>(buffer[34]) << 8) | buffer[35];

            for (int i = 0; i < system_id_length; i++) {
                apdu.phd.system_id.push_back(buffer[36 + i]);
            }


            // ConfigId
            // Expecting INT-U16 from constant values, as defined in enum class ConfigId
            std::uint16_t dev_config_id = buffer[36 + system_id_length] << 8 | buffer[36 + system_id_length + 1];

            // unsafe. TODO: validate
            apdu.phd.config_id = static_cast<ConfigId>(dev_config_id);


            // DataReqModeCapab
            // Expecting SEQUENCE

            // DataReqModeFlags
            // BITS-16

            auto data_req_mode_flags = static_cast<std::uint16_t>(
                buffer[36 + system_id_length + 2] << 8 | buffer[36 + system_id_length + 3]);

            apdu.phd.data_req_mode_capab.mode_flags = helpers::reverse_bits(data_req_mode_flags);


            // init agent count - INT-U8
            // Expecting 1
            std::uint8_t data_req_init_agent_count = buffer[36 + system_id_length + 4];
            //
            // if (data_req_init_agent_count != 1) {
            //     std::cerr << "Data request Init Agent Count not supported: " << data_req_init_agent_count <<
            //             '\n';
            //     return std::nullopt;
            // }
            apdu.phd.data_req_mode_capab.init_agent_count = data_req_init_agent_count;

            // init manager count - INT-U8
            // Expecting 0
            std::uint8_t data_req_init_manager_count = buffer[36 + system_id_length + 5];

            // if (data_req_init_manager_count != 0) {
            //     std::cerr << "Data request Init Manager Count not supported: " << data_req_init_manager_count <<
            //             '\n';
            //     return std::nullopt;
            // }
            apdu.phd.data_req_mode_capab.init_manager_count = data_req_init_manager_count;


            // option-list / AttributeList
            // SEQUENCE OF AVA-Type
            // Expecting count and length probably 0 for now
            // TODO: implement AVA reading

            // option-list-count
            std::uint16_t option_list_count =
                    buffer[36 + system_id_length + 6] << 8 | buffer[
                        36 + system_id_length + 7];

            // if (option_list_count != 0) {
            //     std::cerr << "Unexpected option list count: " << static_cast<int>(option_list_count) << '\n';
            //     return std::nullopt;
            // }

            // option-list-length
            std::uint16_t option_list_length =
                    buffer[36 + system_id_length + 8] << 8 | buffer[
                        36 + system_id_length + 9];

            // if (option_list_length != 0) {
            //     std::cerr << "Unexpected option list length: " << static_cast<int>(option_list_length) << '\n';
            //     return std::nullopt;
            // }

            return apdu;
        }
    };

    struct AareApdu {
        AssociateResult associate_result{};
        DataProtoId data_proto_id{};
        PhdAssociationInformation phd{.system_type = SystemType::Manager};

        void print() const {
            std::cout << "AARE APDU:" << '\n';
            std::cout << "- Associate result: " << static_cast<int>(associate_result) << '\n';
            std::cout << "- Data protocol id: " << static_cast<int>(data_proto_id) << '\n';
            phd.print();
        }

        [[nodiscard]] std::vector<std::uint8_t> to_bytes() const {
            std::vector<std::uint8_t> buffer{};

            // CHOICE (ref 11073-20601 F.4.7)
            // Expecting:
            // INT-U16 Tag
            // INT-U16 Length
            // OCTETS (Encoding of choice)

            // Set APDU CHOICE Type (Tag)
            buffer.push_back(0xE3);
            buffer.push_back(0x00);

            // Set AareApdu CHOICE length (bytes)
            auto phd_buffer = phd.to_bytes();

            std::uint16_t apdu_length = 6 + phd_buffer.size();
            buffer.push_back(static_cast<std::uint8_t>(apdu_length >> 8));
            buffer.push_back(static_cast<std::uint8_t>(apdu_length & 0xFF));

            // Set AssociateResult
            // INT-U16
            buffer.push_back(static_cast<std::uint8_t>(static_cast<std::uint16_t>(associate_result) >> 8));
            buffer.push_back(static_cast<std::uint8_t>(static_cast<std::uint16_t>(associate_result) & 0xFF));

            // Set DataProto
            // SEQUENCE

            // Set DataProtoId
            // INT-U16
            buffer.push_back(static_cast<std::uint8_t>(static_cast<std::uint16_t>(data_proto_id) >> 8));
            buffer.push_back(static_cast<std::uint8_t>(static_cast<std::uint16_t>(data_proto_id) & 0xFF));

            // Set PhdAssociationInformation
            // ANY DEFINED BY data-proto-id (20601)
            // Length INT-U16
            // Encoding of value (PhdAssociationInformation - SEQUENCE)
            buffer.push_back(static_cast<std::uint8_t>(phd_buffer.size() >> 8));
            buffer.push_back(static_cast<std::uint8_t>(phd_buffer.size() & 0xFF));

            buffer.insert(buffer.end(),
                          std::make_move_iterator(phd_buffer.begin()),
                          std::make_move_iterator(phd_buffer.end()));

            return buffer;
        }
    };

    enum class ActionType : std::uint16_t {
        MDC_ACT_SEG_GET = 3085,
        MDC_ACT_DATA_REQUEST = 3099,
        MDC_ACT_SEG_TRIG_XFER = 3100
    };

    struct SegmDataEventDescr {
        std::uint16_t segm_instance{};
        std::uint32_t segm_evt_entry_index{};
        std::uint32_t segm_evt_entry_count{};
        std::bitset<16> segm_evt_status{};
    };

    struct SegmentDataEvent {
        SegmDataEventDescr segm_data_event_descr{};
        std::vector<std::uint8_t> segm_data_event_entries{};
    };

    struct DataApdu {
        std::uint16_t invoke_id;
        DataApduMessage message{};

        std::uint16_t obj_handle{};
        std::uint32_t event_time{};
        EventType event_type{};

        std::uint32_t current_time{};

        ActionType action_type{};

        ConfigReport config_report{}; // used if message is RoivCmipConfirmedEventReport
        ConfigReportRsp config_report_rsp{}; // used if message is RorsCmipConfirmedEventReport

        std::vector<AVA_Type> attribute_list{}; // used if message is RorsCmipGet

        // used if message is RoivCmipConfirmedEventReport
        // and event-type = EventType::MDC_NOTI_SEGMENT_DATA
        SegmentDataEvent segment_data_event{};



        void print() const {
            std::cout << "Data APDU:" << '\n';
            std::cout << "- Invoke ID: " << invoke_id << '\n';
            std::cout << "- Message: " << message << " - " << message_to_string() << '\n';
            if (message == RoivCmipConfirmedEventReport) {
                std::cout << "RoivCmipConfirmedEventReport:" << '\n';
                std::cout << "- Object handle: " << obj_handle << '\n';
                std::cout << "- Event type: " << static_cast<int>(event_type) << " - " << event_type_to_string() <<
                        '\n';
                std::cout << "- Event time: " << event_time << '\n';
                if (event_type == EventType::MDC_NOTI_CONFIG) {
                    config_report.print();
                }
            } else if (message == RorsCmipConfirmedEventReport) {
                std::cout << "RorsCmipConfirmedEventReport:" << '\n';
                std::cout << "- Object handle: " << obj_handle << '\n';
                std::cout << "- Event type: " << static_cast<int>(event_type) << " - " << event_type_to_string() <<
                        '\n';
                std::cout << "- Current time: " << current_time << '\n';
                if (event_type == EventType::MDC_NOTI_CONFIG) {
                    config_report_rsp.print();
                }
            } else if (message == RorsCmipGet) {
                std::cout << "RorsCmipGet:" << '\n';
                std::cout << "- Object handle: " << obj_handle << '\n';
                std::cout << "- Attribute list: " << '\n';
                std::cout << "- Attribute list: " << attribute_list.size() << '\n';
                for (const auto &attribute: attribute_list) {
                    attribute.print();
                }
            }
        }

        std::string message_to_string() const {
            if (message == RoivCmipEventReport) {
                return "RoivCmipEventReport";
            } else if (message == RoivCmipConfirmedEventReport) {
                return "RoivCmipConfirmedEventReport";
            } else if (message == RoivCmipGet) {
                return "RoivCmipGet";
            } else if (message == RoivCmipSet) {
                return "RoivCmipSet";
            } else if (message == RoivCmipConfirmedSet) {
                return "RoivCmipConfirmedSet";
            } else if (message == RoivCmipAction) {
                return "RoivCmipAction";
            } else if (message == RoivCmipConfirmedAction) {
                return "RoivCmipConfirmedAction";
            } else if (message == RorsCmipConfirmedEventReport) {
                return "RorsCmipConfirmedEventReport";
            } else if (message == RorsCmipGet) {
                return "RorsCmipGet";
            } else if (message == RorsCmipConfirmedSet) {
                return "RorsCmipConfirmedSet";
            } else if (message == RorsCmipConfirmedAction) {
                return "RorsCmipConfirmedAction";
            } else if (message == Roer) {
                return "Roer";
            } else if (message == Rorj) {
                return "Rorj";
            } else {
                return "Unknown";
            }
        }

        std::string event_type_to_string() const {
            if (event_type == EventType::MDC_NOTI_CONFIG) {
                return "MDC_NOTI_CONFIG";
            } else if (event_type == EventType::MDC_NOTI_SEGMENT_DATA) {
                return "MDC_NOTI_SEGMENT_DATA";
            } else {
                return "Unknown";
            }
        }

        [[nodiscard]] std::vector<std::uint8_t> to_bytes() const {
            std::vector<std::uint8_t> bytes{};


            if (message == RorsCmipConfirmedEventReport) {
                bytes.push_back(0x00);
                bytes.push_back(0x14);

                bytes.push_back(invoke_id >> 8);
                bytes.push_back(invoke_id & 0xFF);

                bytes.push_back(0x02);
                bytes.push_back(0x01);

                bytes.push_back(0x00);
                bytes.push_back(0x0E);

                bytes.push_back(obj_handle >> 8);
                bytes.push_back(obj_handle & 0xFF);

                bytes.push_back(current_time >> 24);
                bytes.push_back(current_time >> 16);
                bytes.push_back(current_time >> 8);
                bytes.push_back(current_time & 0xFF);

                bytes.push_back(static_cast<std::uint16_t>(event_type) >> 8);
                bytes.push_back(static_cast<std::uint16_t>(event_type) & 0xFF);

                bytes.push_back(0x00);
                bytes.push_back(0x04);

                bytes.push_back(static_cast<std::uint16_t>(config_report_rsp.config_report_id) >> 8);
                bytes.push_back(static_cast<std::uint16_t>(config_report_rsp.config_report_id) & 0xFF);

                bytes.push_back(static_cast<std::uint16_t>(config_report_rsp.config_result) >> 8);
                bytes.push_back(static_cast<std::uint16_t>(config_report_rsp.config_result) & 0xFF);
            } else if (message == RoivCmipGet) {
                bytes.push_back(0x00); // length = 12
                bytes.push_back(0x0C);

                bytes.push_back(invoke_id >> 8);
                bytes.push_back(invoke_id & 0xFF);

                bytes.push_back(0x01); // roiv-cmip-get
                bytes.push_back(0x03);

                bytes.push_back(0x00); // length = 6
                bytes.push_back(0x06);

                bytes.push_back(obj_handle >> 8);
                bytes.push_back(obj_handle & 0xFF);

                // AttributeIdList
                bytes.push_back(0x00); // count = 0
                bytes.push_back(0x00);

                bytes.push_back(0x00); // length = 0
                bytes.push_back(0x00);

            } else if (message == RoivCmipConfirmedAction) {
                if (action_type == ActionType::MDC_ACT_DATA_REQUEST) {
                    bytes.push_back(0x00); // OCTET STRING length 28
                    bytes.push_back(0x1C);

                    bytes.push_back(invoke_id >> 8); // invoke-id
                    bytes.push_back(invoke_id & 0xFF);

                    bytes.push_back(0x01); // CHOICE Remote Operation Invoke | Confirmed Action
                    bytes.push_back(0x07);

                    bytes.push_back(0x00); // CHOICE length 22
                    bytes.push_back(0x16);

                    bytes.push_back(obj_handle >> 8); // object-handle 0
                    bytes.push_back(obj_handle & 0xFF);

                    bytes.push_back(0x00); // action-type MDC_ACT_DATA_REQUEST
                    bytes.push_back(0x1B);

                    bytes.push_back(0x00); // action-info-args.length
                    bytes.push_back(0x10);

                    bytes.push_back(0x01); // data-req-id
                    bytes.push_back(0x00);

                    bytes.push_back(0x84); // data-req-mode Start | Scope Class | Mode Single Rsp
                    bytes.push_back(0x80);

                    bytes.push_back(0x010); // data-req-time
                    bytes.push_back(0x00);
                    bytes.push_back(0x00);
                    bytes.push_back(0x00);

                    bytes.push_back(0x00); // data-req-person-id
                    bytes.push_back(0x00);

                    bytes.push_back(0x00); // data-req-class MDC_MOC_VMO_METRIC_NU
                    bytes.push_back(0x06);

                    bytes.push_back(0x00); // data-req-handle-list
                    bytes.push_back(0x00);
                    bytes.push_back(0x00);
                    bytes.push_back(0x00);
                } else if (action_type == ActionType::MDC_ACT_SEG_GET) {
                    // DataApdu
                    bytes.push_back(0x00); //OCTET STRING length of DataApdu packets
                    bytes.push_back(0x12);

                    bytes.push_back(invoke_id >> 8); // invoke-id
                    bytes.push_back(invoke_id & 0xFF);

                    bytes.push_back(0x01); // CHOICE Remote Operation Invoke | Confirmed Action
                    bytes.push_back(0x07);

                    bytes.push_back(0x00); // CHOICE length
                    bytes.push_back(0x0c);

                    // ActionArgumentSimple
                    bytes.push_back(obj_handle >> 8); // object-handle
                    bytes.push_back(obj_handle & 0xFF);

                    bytes.push_back(static_cast<std::uint16_t>(action_type) >> 8); // action-type
                    bytes.push_back(static_cast<std::uint16_t>(action_type) & 0xFF);

                    bytes.push_back(0x00); // action-info-args.length
                    bytes.push_back(0x06);

                    // SegmSelection
                    bytes.push_back(0x00); // choice
                    bytes.push_back(0x01);

                    bytes.push_back(0x00); // length
                    bytes.push_back(0x02);

                    bytes.push_back(0x00); // all_segments
                    bytes.push_back(0x00);
                } else if (action_type == ActionType::MDC_ACT_SEG_TRIG_XFER) {
                    // DataApdu
                    bytes.push_back(0x00); //OCTET STRING length of DataApdu packets
                    bytes.push_back(0x0e);

                    bytes.push_back(invoke_id >> 8); // invoke-id
                    bytes.push_back(invoke_id & 0xFF);

                    bytes.push_back(0x01); // CHOICE Remote Operation Invoke | Confirmed Action
                    bytes.push_back(0x07);

                    bytes.push_back(0x00); // CHOICE length
                    bytes.push_back(0x08);

                    // ActionArgumentSimple
                    bytes.push_back(obj_handle >> 8); // object-handle
                    bytes.push_back(obj_handle & 0xFF);

                    bytes.push_back(static_cast<std::uint16_t>(action_type) >> 8); // action-type
                    bytes.push_back(static_cast<std::uint16_t>(action_type) & 0xFF);

                    bytes.push_back(0x00); // action-info-args.length
                    bytes.push_back(0x02);

                    // TrigSegmDataXferReq
                    bytes.push_back(0x00); // instance number
                    bytes.push_back(0x00);
                }
            }


            return bytes;
        }
    };

    struct PrstApdu {
        DataApdu data_apdu{};

        static void print_attr_val_map(const std::vector<std::uint8_t> &value) {
            std::cout << "AVM bytes: " << helpers::vector_to_hex(value) << '\n';
        }

        static void print_attr_type_value(const AVA_Type &ava) {
            if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_ID_TYPE)) {
                std::cout << "Attribute id: MDC_ATTR_ID_TYPE\n";
                std::cout << "- Attribute value: " << '\n';
                uint16_t nomenclature_partition = ava.value[0] << 8 | ava.value[1];
                std::cout << "-- nomenclature partition: " << nomenclature_partition;
                if (nomenclature_partition == static_cast<uint16_t>(PartitionCode::MDC_PART_PHD_DM)) {
                    std::cout << " (MDC_PART_PHD_DM)\n";
                } else if (nomenclature_partition == static_cast<uint16_t>(PartitionCode::MDC_PART_SCADA)) {
                    std::cout << " (MDC_PART_PHD_SCADA)\n";
                } else {
                    std::cout << " (unknown)\n";
                }
                uint16_t term_code_id = ava.value[2] << 8 | ava.value[3];
                std::cout << "-- term code id: " << term_code_id << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_METRIC_SPEC_SMALL)) {
                std::cout << "Attribute id: MDC_ATTR_METRIC_SPEC_SMALL\n";
                uint16_t mss = helpers::reverse_bits(static_cast<uint16_t>(ava.value[0] << 8 | ava.value[1]));
                std::bitset<16> mss_bitset(mss);
                std::cout << "- Attribute value: " << std::hex << std::uppercase << std::setfill('0') << std::setw(2) <<
                        static_cast<int>(ava.value[0]) << " " << static_cast<int>(ava.value[1]) << std::dec << '\n';
                std::cout << "-- MetricSpecSmall: " << mss_bitset.to_string() << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_UNIT_CODE)) {
                std::cout << "Attribute id: MDC_ATTR_UNIT_CODE\n";
                uint16_t unit_code = ava.value[0] << 8 | ava.value[1];
                std::cout << "- Attribute value: " << unit_code << '\n';
                if (unit_code == static_cast<uint16_t>(UnitCode::MDC_DIM_MILLI_G_PER_DL)) {
                    std::cout << "-- UnitCode: " << "MDC_DIM_MILLI_G_PER_DL" << '\n';
                    std::cout << "-- UnitCode: " << "mg / dL" << '\n';
                }
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_ATTRIBUTE_VAL_MAP)) {
                std::cout << "Attribute id: MDC_ATTR_ATTRIBUTE_VAL_MAP\n";
                print_attr_val_map(ava.value);
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_PM_STORE_CAPAB)) {
                std::cout << "Attribute id: MDC_ATTR_PM_STORE_CAPAB\n";
                uint16_t pm_store_capab =
                        helpers::reverse_bits(static_cast<uint16_t>(ava.value[0] << 8 | ava.value[1]));
                std::bitset<16> pmsc_bitset(pm_store_capab);
                std::cout << "- Attribute value: " << std::hex << std::uppercase << std::setfill('0') << std::setw(2) <<
                        static_cast<int>(ava.value[0]) << " " << static_cast<int>(ava.value[1]) << std::dec << '\n';
                std::cout << "-- MetricSpecSmall: " << pmsc_bitset.to_string() << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_METRIC_STORE_SAMPLE_ALG)) {
                std::cout << "Attribute id: MDC_ATTR_METRIC_STORE_SAMPLE_ALG\n";
                uint16_t store_sample_algorithm = helpers::reverse_bits(
                    static_cast<uint16_t>(ava.value[0] << 8 | ava.value[1]));
                std::cout << "- Attribute value: " << store_sample_algorithm << std::dec << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_METRIC_STORE_CAPAC_CNT)) {
                std::cout << "Attribute id: MDC_ATTR_METRIC_STORE_CAPAC_CNT\n";
                std::uint32_t store_capacity_count =
                        ava.value[0] << 24 | ava.value[1] << 16 | ava.value[2] << 8 | ava.value[3];;
                std::cout << "- Attribute value: " << store_capacity_count << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_METRIC_STORE_USAGE_CNT)) {
                std::cout << "Attribute id: MDC_ATTR_METRIC_STORE_USAGE_CNT\n";
                std::uint32_t store_capacity_count =
                        ava.value[0] << 24 | ava.value[1] << 16 | ava.value[2] << 8 | ava.value[3];;
                std::cout << "- Attribute value: " << store_capacity_count << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_OP_STAT)) {
                std::cout << "Attribute id: MDC_ATTR_OP_STAT\n";
                std::uint32_t operational_state = ava.value[0] << 8 | ava.value[3];;
                std::cout << "- Attribute value: " << operational_state << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_NUM_SEG)) {
                std::cout << "Attribute id: MDC_ATTR_NUM_SEG\n";
                std::uint16_t num_segments = ava.value[0] << 8 | ava.value[1];;
                std::cout << "- Attribute value: " << num_segments << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_PM_STORE_LABEL_STRING)) {
                std::cout << "Attribute id: MDC_ATTR_PM_STORE_LABEL_STRING\n";
                uint16_t pm_store_label_string_length = ava.value[0] << 8 | ava.value[1];
                std::string_view sub_str(reinterpret_cast<const char *>(ava.value.data() + 2),
                                         pm_store_label_string_length);
                std::cout << "- Attribute value: " << pm_store_label_string_length << '\n';
            } else if (ava.id == static_cast<uint16_t>(AttributeId::MDC_ATTR_CLEAR_TIMEOUT)) {
                std::cout << "Attribute id: MDC_ATTR_CLEAR_TIMEOUT\n";
                std::uint32_t clear_timeout = ava.value[0] << 24 | ava.value[1] << 16 | ava.value[2] << 8 | ava.value[
                                                  3];;
                std::cout << "- Attribute value: " << clear_timeout << '\n';
            } else {
                std::cout << "Attribute id: unknown " << '\n';
            }
            std::cout << "- Attribute value (hex): " << helpers::vector_to_hex(ava.value) << '\n';
        }

        [[nodiscard]] static PrstApdu from_bytes(std::span<const std::uint8_t> buffer) {

            // Check PrstApdu CHOICE length (bytes)
            // std::uint16_t apdu_length = buffer[2] << 8 | buffer[3];

            // PrstApdu length (bytes)
            // std::uint16_t dataapdu_length = buffer[4] << 8 | buffer[5];

            PrstApdu apdu{};

            // DataApdu
            // SEQUENCE

            // InvokeIDType
            // INT-U16
            apdu.data_apdu.invoke_id = buffer[6] << 8 | buffer[7];

            // Message
            // Expecting CHOICE
            // Tag - INT-U16
            // Length - INT-U16
            // Encoding OCTETs

            // Message id (Tag)
            apdu.data_apdu.message = static_cast<DataApduMessage>(buffer[8] << 8 | buffer[9]);

            // Message CHOICE length
            //std::uint16_t message_length = buffer[10] << 8 | buffer[11];

            // if (message_length + 12 != buffer.size()) {
            //     std::cerr << "Data APDU message length is invalid. Expected: " << buffer.size() - 12 << " Actual: " <<
            //             message_length << '\n';
            //     return std::nullopt;
            // }

            if (apdu.data_apdu.message == DataApduMessage::RoivCmipConfirmedEventReport) {

                // EventReportArgumentSimple
                // Expecting SEQUENCE

                // obj-handle
                // HANDLE / INT-U16
                std::uint16_t obj_handle = buffer[12] << 8 | buffer[13];
                apdu.data_apdu.obj_handle = obj_handle;

                // event-time
                // Expecting relative time as INT-U32
                // relative to what?
                std::uint32_t event_time = buffer[14] << 24 | buffer[15] << 16 | buffer[16] << 8 | buffer[17];
                apdu.data_apdu.event_time = event_time;

                // event-type
                // Expecting OID-Type / INT-U16
                // - from nom-part-obj partition / subpartition MDC_NOTI_*
                std::uint16_t event_type = buffer[18] << 8 | buffer[19];
                apdu.data_apdu.event_type = static_cast<EventType>(event_type);

                if (apdu.data_apdu.event_type == EventType::MDC_NOTI_CONFIG) {
                    // ANY DEFINED BY event-type MDC_NOTI_CONFIG
                    // Expecting length (INT-U16) and encoding octets of ConfigReport

                    std::uint16_t config_report_length = buffer[20] << 8 | buffer[21];
                    // if (config_report_length + 22 != buffer.size()) {
                    //     std::cerr << "ConfigReport length is invalid. Expected: " << buffer.size() - 22 << " Actual: "
                    //             <<
                    //             message_length << '\n';
                    //     return std::nullopt;
                    // }

                    // ConfigReport
                    // SEQUENCE

                    // config-report-id
                    // Expecting INT-U16 / ConfigId
                    std::uint16_t config_report_id = buffer[22] << 8 | buffer[23];
                    // unsafe ?
                    // validate id against association request/response config id ?
                    apdu.data_apdu.config_report.config_report_id = static_cast<ConfigId>(config_report_id);

                    // config-obj-list / ConfigObjectList (11073-20601 A.11.5)
                    // Expecting SEQUENCE OF (11073-20601 F.4.6) ConfigObject:
                    // Count (INT-U16)
                    // Length (INT-U16)
                    // ConfigObject encoding octets

                    std::uint16_t config_obj_list_count = buffer[24] << 8 | buffer[25];

                    // List length (bytes)
                    std::uint16_t config_obj_list_length = buffer[26] << 8 | buffer[27];
                    // if (config_obj_list_length + 28 != buffer.size()) {
                    //     std::cerr << "ConfigObjectList length is invalid. Expected: " << buffer.size() - 28 <<
                    //             " Actual: "
                    //             <<
                    //             message_length << '\n';
                    //     return std::nullopt;
                    // }


                    // Iterate through all config objects
                    //  - iterate through all config object attributes
                    // Add to list of config objects for config report

                    std::uint16_t next_object_index = 28;
                    for (int i = 0; i < config_obj_list_count; i++) {
                        // Read next config object
                        //std::cout << "Reading config object " << i + 1 << '\n';

                        std::uint16_t config_obj_class = buffer[next_object_index] << 8 | buffer[next_object_index + 1];
                        //std::cout << "Config object class: " << config_obj_class << '\n';

                        std::uint16_t config_obj_handle =
                                buffer[next_object_index + 2] << 8 | buffer[next_object_index + 3];
                        //std::cout << "Config object handle: " << config_obj_handle << '\n';

                        ConfigObject config_object{};
                        config_object.object_class = config_obj_class;
                        config_object.object_handle = config_obj_handle;


                        // AttributeList
                        // SEQUENCE OF AVA-Type

                        std::uint16_t att_list_seq_count =
                                buffer[next_object_index + 4] << 8 | buffer[next_object_index + 5];
                        //std::cout << "Attribute count: " << att_list_seq_count << '\n';

                        std::uint16_t att_list_seq_length =
                                buffer[next_object_index + 6] << 8 | buffer[next_object_index + 7];
                        //std::cout << "Attribute length: " << att_list_seq_length << '\n';

                        std::uint16_t next_att_index = next_object_index + 8;
                        for (int j = 0; j < att_list_seq_count; j++) {
                            //std::cout << "Reading attribute " << j + 1 << '\n';

                            std::uint16_t att_id =
                                    buffer[next_att_index] << 8 | buffer[next_att_index + 1];
                            //std::cout << "Attribute id: " << att_id << '\n';

                            std::uint16_t att_length =
                                    buffer[next_att_index + 2] << 8 | buffer[next_att_index + 3];
                            //std::cout << "Attribute length: " << att_length << '\n';


                            std::vector<std::uint8_t> att_value{};
                            att_value.insert(att_value.end(),
                                             std::make_move_iterator(buffer.begin() + next_att_index + 4),
                                             std::make_move_iterator(buffer.begin() + next_att_index + 4 + att_length));
                            //std::cout << "Attribute value size: " << att_value.size() << '\n';

                            AVA_Type ava{};
                            ava.id = att_id;
                            ava.value = att_value;
                            config_object.attribute_list.push_back(ava);

                            // print_attr_type_value(ava);

                            next_att_index += att_length + 4;
                        }

                        next_object_index += att_list_seq_length + 8;
                        apdu.data_apdu.config_report.config_objects.push_back(config_object);
                    }
                } else if (apdu.data_apdu.event_type == EventType::MDC_NOTI_SEGMENT_DATA) {
                    // ANY DEFINED BY event-type MDC_NOTI_CONFIG
                    // Expecting length (INT-U16) and encoding octets of SegmentDataEvent

                    std::uint16_t segm_data_length = buffer[20] << 8 | buffer[21];

                    // SegmentDataEvent
                    // SEQUENCE

                    // segm-data-event-descr SegmDataEventDescr
                    // - segm-instance InstNumber
                    // - segm-evt-entry-index INT-U32
                    // - segm-evt-entry-count INT-U32
                    // - segm-evt-status SegmEvtStatus

                    std::uint16_t segm_instance = buffer[22] << 8 | buffer[23];
                    std::cout << "segm-instance: " << segm_instance << '\n';
                    apdu.data_apdu.segment_data_event.segm_data_event_descr.segm_instance = segm_instance;
                    std::uint32_t segm_evt_entry_index = buffer[24] << 24 | buffer[25] << 16 | buffer[26] << 8 | buffer[27];
                    std::cout << "segm-evt-entry-index: " << segm_evt_entry_index << '\n';
                    apdu.data_apdu.segment_data_event.segm_data_event_descr.segm_evt_entry_index = segm_evt_entry_index;
                    std::uint32_t segm_evt_entry_count = buffer[28] << 24 | buffer[29] << 16 | buffer[30] << 8 | buffer[31];
                    std::cout << "segm-evt-entry-count: " << segm_evt_entry_count << '\n';
                    apdu.data_apdu.segment_data_event.segm_data_event_descr.segm_evt_entry_count = segm_evt_entry_count;
                    std::uint16_t segm_evt_status = buffer[32] << 8 | buffer[33];
                    std::cout << "segm-evt-status: " << std::bitset<16>(helpers::reverse_bits(segm_evt_status)).to_string() << '\n';
                    apdu.data_apdu.segment_data_event.segm_data_event_descr.segm_evt_status = std::bitset<16>(helpers::reverse_bits(segm_evt_status));

                    // segm-data-event-entries OCTET STRING
                    std::uint16_t segm_data_event_entries_length = (static_cast<std::uint16_t>(buffer[34]) << 8) | buffer[35];
                    std::cout << "segm_data_event_entries_length: " << segm_data_event_entries_length << '\n';

                    for (int i = 0; i < segm_evt_entry_count; i++) {
                        std::cout << "TS: " << '\n';
                        std::cout << " -- year: " << helpers::bcd_to_int(buffer[36 + (i * 12)]) << helpers::bcd_to_int(buffer[37 + (i * 12)]) << '\n';
                        std::cout << " -- month: " << helpers::bcd_to_int(buffer[38 + (i * 12)])<< '\n';
                        std::cout << " -- day: " << helpers::bcd_to_int(buffer[39 + (i * 12)])<< '\n';
                        std::cout << " -- hour: " << helpers::bcd_to_int(buffer[40 + (i * 12)])<< '\n';
                        std::cout << " -- minute: " << helpers::bcd_to_int(buffer[41 + (i * 12)])<< '\n';
                        std::cout << " -- second: " << helpers::bcd_to_int(buffer[42 + (i * 12)])<< '\n';
                        std::cout << " -- sec-fractions: " << helpers::bcd_to_int(buffer[43 + (i * 12)])<< '\n';
                        std::cout << "Measurement: " << '\n';
                        std::cout << " -- value: " << std::fixed << std::setprecision(1) << (helpers::sfloat_to_float(buffer[44 + (i * 12)] << 8 | buffer[45 + (i * 12)]) / 18.016) << '\n';
                        std::cout << " -- state: " << static_cast<std::uint16_t>(buffer[46 + (i * 12)] << 8 | buffer[47 + (i * 12)]) << '\n';
                    }

                    std::uint16_t segm_data_event_entries_offset = 36;
                    std::vector<std::uint8_t> segm_data_event_entries{};
                    segm_data_event_entries.insert(segm_data_event_entries.end(), std::make_move_iterator(buffer.begin() + segm_data_event_entries_offset), std::make_move_iterator(buffer.begin() + segm_data_event_entries_offset + segm_data_event_entries_length));
                    std::cout << "segm_data_event_entries: " << helpers::vector_to_hex(segm_data_event_entries) << '\n';
                    apdu.data_apdu.segment_data_event.segm_data_event_entries = segm_data_event_entries;

                }
            } else if (apdu.data_apdu.message == DataApduMessage::RorsCmipGet) {
                // GetResultSimple
                // Expecting SEQUENCE

                // obj-handle
                // HANDLE / INT-U16
                std::uint16_t obj_handle = buffer[12] << 8 | buffer[13];
                apdu.data_apdu.obj_handle = obj_handle;

                // AttributeList
                // SEQUENCE OF AVA-Type
                int next_object_index = 10;
                std::vector<AVA_Type> attribute_list{};

                std::uint16_t att_list_seq_count =
                        buffer[next_object_index + 4] << 8 | buffer[next_object_index + 5];
                //std::cout << "Attribute count: " << att_list_seq_count << '\n';

                std::uint16_t att_list_seq_length =
                        buffer[next_object_index + 6] << 8 | buffer[next_object_index + 7];
                //std::cout << "Attribute length: " << att_list_seq_length << '\n';

                std::uint16_t next_att_index = next_object_index + 8;
                for (int j = 0; j < att_list_seq_count; j++) {
                    //std::cout << "Reading attribute " << j + 1 << '\n';

                    std::uint16_t att_id =
                            buffer[next_att_index] << 8 | buffer[next_att_index + 1];
                    //std::cout << "Attribute id: " << att_id << '\n';

                    std::uint16_t att_length =
                            buffer[next_att_index + 2] << 8 | buffer[next_att_index + 3];
                    //std::cout << "Attribute length: " << att_length << '\n';


                    std::vector<std::uint8_t> att_value{};
                    att_value.insert(att_value.end(),
                                     std::make_move_iterator(buffer.begin() + next_att_index + 4),
                                     std::make_move_iterator(buffer.begin() + next_att_index + 4 + att_length));
                    //std::cout << "Attribute value size: " << att_value.size() << '\n';

                    AVA_Type ava{};
                    ava.id = att_id;
                    ava.value = att_value;
                    attribute_list.push_back(ava);

                    //print_attr_type_value(ava);

                    next_att_index += att_length + 4;
                }
                apdu.data_apdu.attribute_list = attribute_list;
            }

            return apdu;
        }

        [[nodiscard]] std::vector<std::uint8_t> to_bytes() const {
            std::vector<std::uint8_t> buffer;

            // Set APDU CHOICE Type
            buffer.push_back(0xe7);
            buffer.push_back(0x00);

            // Set PrstApdu CHOICE length (bytes)
            auto data_buffer = data_apdu.to_bytes();

            std::uint16_t apdu_length = data_buffer.size();
            std::cout << "APDU CHOICE Length: " << apdu_length << '\n';
            buffer.push_back(static_cast<std::uint8_t>(apdu_length >> 8));
            buffer.push_back(static_cast<std::uint8_t>(apdu_length & 0xFF));

            // Fill in DataApdu bytes
            buffer.insert(buffer.end(),
                          std::make_move_iterator(data_buffer.begin()),
                          std::make_move_iterator(data_buffer.end()));

            return buffer;
        }


        void print() const {
            std::cout << "PRST APDU:" << '\n';
            data_apdu.print();
        }
    };

    enum class AbortReason : std::uint8_t {
        Undefined,
        BufferOverflow,
        ResponseTimeout,
        ConfigurationTimeout
    };

    struct AbrtApdu {
        AbortReason reason{};

        void print() const {
            std::cout << "Association Abort APDU:" << '\n';
            std::cout << "Reason: ";
            if (reason == AbortReason::Undefined) {
                std::cout << "Undefined" << '\n';
            } else if (reason == AbortReason::BufferOverflow) {
                std::cout << "BufferOverflow" << '\n';
            } else if (reason == AbortReason::ResponseTimeout) {
                std::cout << "ResponseTimeout" << '\n';
            } else if (reason == AbortReason::ConfigurationTimeout) {
                std::cout << "ConfigurationTimeout" << '\n';
            }
        }

        [[nodiscard]] std::vector<std::uint8_t> to_bytes() const {
            std::vector<std::uint8_t> bytes{};

            bytes.push_back(0xE6); // tag
            bytes.push_back(0x00);

            bytes.push_back(0x00); // length
            bytes.push_back(0x02);

            bytes.push_back(static_cast<std::uint16_t>(reason) >> 8);
            bytes.push_back(static_cast<std::uint16_t>(reason) & 0xFF);

            return bytes;
        }

        [[nodiscard]] static std::optional<AbrtApdu> from_bytes(std::span<const std::uint8_t> buffer) {
            // expect buffer has been validated and contains valid tag and length
            AbrtApdu abrt_apdu{};
            abrt_apdu.reason = static_cast<AbortReason>(buffer[4] << 8 | buffer[5]);
            return abrt_apdu;
        }
    };


    enum class ReleaseRequestReason : std::uint16_t {
        Normal,
        NoMoreConfiguration,
        ConfigurationChanged
    };

    struct RlrqApdu {
        ReleaseRequestReason reason{};

        void print() const {
            std::cout << "Association Release Request APDU:" << '\n';
            std::cout << "Reason: ";
            if (reason == ReleaseRequestReason::Normal) {
                std::cout << "Normal" << '\n';
            } else if (reason == ReleaseRequestReason::NoMoreConfiguration) {
                std::cout << "NoMoreConfiguration" << '\n';
            } else if (reason == ReleaseRequestReason::ConfigurationChanged) {
                std::cout << "ConfigurationChanged" << '\n';
            }
        }

        [[nodiscard]] std::vector<std::uint8_t> to_bytes() const {
            std::vector<std::uint8_t> bytes{};

            bytes.push_back(0xE4); // tag
            bytes.push_back(0x00);

            bytes.push_back(0x00); // length
            bytes.push_back(0x02);

            bytes.push_back(static_cast<std::uint16_t>(reason) >> 8);
            bytes.push_back(static_cast<std::uint16_t>(reason) & 0xFF);

            return bytes;
        }

        [[nodiscard]] static std::optional<RlrqApdu> from_bytes(std::span<const std::uint8_t> buffer) {
            // expect buffer has been validated and contains valid tag and length
            RlrqApdu rlrq_apdu{};
            rlrq_apdu.reason = static_cast<ReleaseRequestReason>(buffer[4] << 8 | buffer[5]);
            return rlrq_apdu;
        }
    };


    enum class ReleaseResponseReason : std::uint16_t {
        Normal
    };

    struct RlreApdu {
        ReleaseResponseReason reason{};

        void print() const {
            std::cout << "Association Release Response APDU:" << '\n';
            std::cout << "Reason: ";
            if (reason == ReleaseResponseReason::Normal) {
                std::cout << "Normal" << '\n';
            }
        }

        [[nodiscard]] std::vector<std::uint8_t> to_bytes() const {
            std::vector<std::uint8_t> bytes{};

            bytes.push_back(0xE5); // tag
            bytes.push_back(0x00);

            bytes.push_back(0x00); // length
            bytes.push_back(0x02);

            bytes.push_back(static_cast<std::uint16_t>(reason) >> 8);
            bytes.push_back(static_cast<std::uint16_t>(reason) & 0xFF);

            return bytes;
        }

        [[nodiscard]] static std::optional<RlreApdu> from_bytes(std::span<const std::uint8_t> buffer) {
            // expect buffer has been validated and contains valid tag and length
            RlreApdu rlrq_apdu{};
            rlrq_apdu.reason = static_cast<ReleaseResponseReason>(buffer[4] << 8 | buffer[5]);
            return rlrq_apdu;
        }
    };


    namespace validators {
        bool packet_has_minium_size(std::span<const std::uint8_t> buffer) {
            return buffer.size() >= 4;
        }

        bool packet_has_known_apdu_type(std::span<const std::uint8_t> buffer) {
            return (buffer[0] >= 0xe2 && buffer[0] <= 0xe7 && buffer[1] == 0x00);
        }

        bool packet_has_valid_reported_length(std::span<const std::uint8_t> buffer) {
            std::uint16_t apdu_length = buffer[2] << 8 | buffer[3];
            return (apdu_length + 4 == buffer.size());
        }

        bool packet_has_expected_apdu_type(std::span<const std::uint8_t> buffer, std::uint8_t apdu_type) {
            return (buffer[0] == apdu_type && buffer[1] == 0x00); // TODO: consider removing second check
        }

        bool has_valid_association_version(std::uint32_t association_version) {
            return (association_version == static_cast<std::uint32_t>(AssociationVersion::Version1));
        }

        bool has_valid_protocol_version(std::uint32_t protocol_version) {
            return
            (protocol_version == static_cast<std::uint32_t>(ProtocolVersion::Version1) ||
             protocol_version == static_cast<std::uint32_t>(ProtocolVersion::Version2) ||
             protocol_version == static_cast<std::uint32_t>(ProtocolVersion::Version3) ||
             protocol_version == static_cast<std::uint32_t>(ProtocolVersion::Version4));
        }

        bool has_valid_data_proto_id(std::uint16_t proto_id) {
            return (proto_id == static_cast<std::uint16_t>(DataProtoId::DataProtoIdEmpty) ||
                    proto_id == static_cast<std::uint16_t>(DataProtoId::DataProtoId20601) ||
                    proto_id == static_cast<std::uint16_t>(DataProtoId::DataProtoIdExternal));
        }

        bool has_valid_encoding_rules(std::uint16_t encoding_rules) {
            return ((encoding_rules & 0x1FFF) == 0);
        }

        bool has_valid_nomenclature_version(std::uint32_t nomenclature_version) {
            return ((nomenclature_version == static_cast<std::uint32_t>(NomenclatureVersion::Version1)) ||
                    (nomenclature_version == static_cast<std::uint32_t>(NomenclatureVersion::Version2)) ||
                    (nomenclature_version == static_cast<std::uint32_t>(NomenclatureVersion::Version3)));
        }

        bool has_valid_functional_units(std::uint32_t functional_units) {
            return (functional_units & 0x1FFFFFFF) == 0;
        }

        bool has_valid_system_type(std::uint32_t system_type) {
            return (system_type == static_cast<std::uint32_t>(SystemType::Agent) ||
                    system_type == static_cast<std::uint32_t>(SystemType::Manager));
        }

        bool has_valid_system_id(std::span<const std::uint8_t> system_id) {
            return (!system_id.empty());
        }
    }
}
