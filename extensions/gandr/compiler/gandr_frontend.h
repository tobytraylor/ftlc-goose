#pragma once
#include <stdint.h>
#if (defined(__GNUC__) || defined(__clang__)) && !defined(__TINYC__)
#define GS_ALIGN1 __attribute__((aligned(1)))
#else
#define GS_ALIGN1
#endif
typedef int16_t gs_i16 GS_ALIGN1;
typedef int32_t gs_i32 GS_ALIGN1;
typedef int64_t gs_i64 GS_ALIGN1;
typedef uint16_t gs_u16 GS_ALIGN1;
typedef uint32_t gs_u32 GS_ALIGN1;
typedef uint64_t gs_u64 GS_ALIGN1;
typedef float gs_f32 GS_ALIGN1;
typedef double gs_f64 GS_ALIGN1;
typedef struct gs_stack gs_stack;
#pragma pack(push, 1)
typedef struct { uint8_t *base; int64_t len; } gs_rhdr;
typedef struct { gs_rhdr *hdr; gs_stack *stk; } gs_rref;
typedef struct { gs_rhdr *hdr; gs_stack *stk; gs_rhdr *fl; gs_stack *flstk; } gs_pref;

typedef struct { double e[23]; } a23_f64;

typedef struct { uint64_t e[20]; } a20_u64;

typedef struct { uint64_t e[28]; } a28_u64;

typedef struct { uint64_t e[1392]; } a1392_u64;

typedef struct { uint8_t *data; int64_t len; } sl_u8;

typedef struct gs_Text_g2 gs_Text_g2;
struct gs_Text_g2 {
    int64_t start_g;
    int64_t len_g;
};

typedef struct { uint32_t e[64]; } a64_u32;

typedef struct { int32_t e[16]; } a16_i32;

typedef struct { int64_t e[16]; } a16_i64;

typedef struct { gs_Text_g2 e[16]; } a16_gs_Text_g2;

typedef struct gs_Value_g2 gs_Value_g2;
struct gs_Value_g2 {
    gs_Text_g2 code_g;
    int32_t typ_g;
    uint64_t deps_g;
    uint64_t leaf_deps_g;
    uint64_t leaf_sources_g;
    uint64_t unfiltered_deps_g;
    uint8_t leaf_complete_g;
    int32_t leaf_root_type_g;
    gs_Text_g2 leaf_path_g;
    gs_Text_g2 active_deps_g;
    int64_t root_g;
    int64_t projection_bounds_g;
    gs_Text_g2 member_path_g;
    int64_t latest_field_g;
    int64_t pending_field_g;
    int64_t callback_g;
    int32_t callback_type_g;
    int32_t callback_result_type_g;
    int64_t literal_bytes_g;
    int64_t children_g;
    int32_t resource_g;
    int32_t resource_contract_g;
    int32_t resource_op_g;
};

typedef struct gs_Node_g2 gs_Node_g2;
typedef struct gs_List_g2 gs_List_g2;
struct gs_List_g2 {
    int64_t head_g;
    int64_t tail_g;
    int64_t count_g;
};

struct gs_Node_g2 {
    int32_t kind_g;
    gs_Text_g2 text_g;
    gs_Text_g2 aux_g;
    int64_t a_g;
    int64_t b_g;
    int64_t c_g;
    gs_List_g2 list_g;
    gs_List_g2 attrs_g;
    uint8_t flag_g;
    int64_t pos_g;
    gs_Text_g2 file_g;
    gs_Text_g2 source_text_g;
    int64_t member_name_pos_g;
    int64_t member_name_end_g;
    int64_t type_name_pos_g;
    int64_t type_name_end_g;
    int64_t resolved_member_g;
};

typedef struct { gs_Text_g2 e[32]; } a32_gs_Text_g2;

typedef struct gs_Env_g2 gs_Env_g2;
typedef struct gs_Binding_g2 gs_Binding_g2;
struct gs_Binding_g2 {
    gs_Text_g2 name_g;
    int32_t kind_g;
    int64_t field_g;
    gs_Value_g2 value_g;
};

typedef struct { gs_Binding_g2 e[128]; } a128_gs_Binding_g2;

struct gs_Env_g2 {
    a128_gs_Binding_g2 entries_g;
    int64_t count_g;
};

typedef struct language_server_Document_g15 language_server_Document_g15;
typedef struct { uint16_t len; uint8_t e[8192]; } l8192_u8;

typedef struct { uint32_t len; uint8_t e[262144]; } l262144_u8;

struct language_server_Document_g15 {
    l8192_u8 uri_g;
    l8192_u8 path_g;
    l262144_u8 body_g;
    int64_t version_g;
    uint8_t opened_g;
    uint8_t warned_g;
};

typedef struct { language_server_Document_g15 e[16]; } a16_language_server_Document_g15;

typedef struct language_server_DeferredMeta_g15 language_server_DeferredMeta_g15;
struct language_server_DeferredMeta_g15 {
    uint8_t has_id_g;
    uint8_t canceled_g;
    int64_t id_offset_g;
    int64_t id_len_g;
};

typedef struct { language_server_DeferredMeta_g15 e[16]; } a16_language_server_DeferredMeta_g15;

typedef struct gs_Token_g2 gs_Token_g2;
struct gs_Token_g2 {
    gs_Text_g2 value_g;
    int64_t pos_g;
    int32_t kind_g;
};

typedef struct json_Node_g4 json_Node_g4;
typedef json_Node_g4 *o_json_Node_g4 GS_ALIGN1;
typedef struct json_Number_g4 json_Number_g4;
struct json_Number_g4 {
    double value_g;
    int64_t int_g;
    uint8_t is_int_g;
    int64_t end_g;
};

typedef struct { gs_u32 *data; int64_t len; } sl_u32;

typedef struct { uint8_t e[64]; } a64_u8;

typedef struct gs_ModuleImport_g2 gs_ModuleImport_g2;
struct gs_ModuleImport_g2 {
    gs_Text_g2 path_g;
    gs_Text_g2 owner_g;
    gs_Text_g2 alias_g;
    uint8_t ordinary_g;
    int64_t path_pos_g;
};

typedef gs_i64 *r_i64 GS_ALIGN1;
typedef gs_List_g2 *r_gs_List_g2 GS_ALIGN1;
typedef struct { gs_i64 *data; int64_t len; } sl_i64;

typedef struct resource_contracts_Signature_g18 resource_contracts_Signature_g18;
struct resource_contracts_Signature_g18 {
    a64_u8 module_g;
    a64_u8 name_g;
    a64_u8 parameter_g;
    a64_u8 result_g;
};

typedef struct gs_ResourceOperation_g2 gs_ResourceOperation_g2;
struct gs_ResourceOperation_g2 {
    gs_Text_g2 module_g;
    gs_Text_g2 name_g;
    gs_Text_g2 parameter_g;
    gs_Text_g2 result_g;
};

typedef struct resource_analysis_Result_g17 resource_analysis_Result_g17;
struct resource_analysis_Result_g17 {
    int32_t code_g;
    int64_t node_g;
    int32_t cleanup_count_g;
    int32_t consumed_count_g;
};

typedef struct gs_Component_g2 gs_Component_g2;
struct gs_Component_g2 {
    gs_Text_g2 name_g;
    gs_List_g2 props_g;
    gs_List_g2 declarations_g;
    gs_List_g2 callbacks_g;
    gs_List_g2 context_g;
    int64_t tree_g;
    gs_Text_g2 origin_file_g;
    int64_t name_pos_g;
};

typedef struct resource_contracts_Contract_g18 resource_contracts_Contract_g18;
struct resource_contracts_Contract_g18 {
    a64_u8 resource_g;
    resource_contracts_Signature_g18 issuer_g;
    resource_contracts_Signature_g18 inspect_g;
    resource_contracts_Signature_g18 consume_g;
    resource_contracts_Signature_g18 cleanup_g;
};

typedef struct async_compiler_Expr_g14 async_compiler_Expr_g14;
struct async_compiler_Expr_g14 {
    int32_t kind_g;
    gs_Text_g2 text_g;
    int64_t a_g;
    int64_t b_g;
    int64_t c_g;
    int64_t callee_g;
    int64_t imported_g;
    int32_t typ_g;
    int64_t slot_g;
    gs_List_g2 args_g;
};

typedef struct async_compiler_Env_g14 async_compiler_Env_g14;
typedef async_compiler_Env_g14 *r_async_compiler_Env_g14 GS_ALIGN1;
typedef struct { gs_Text_g2 e[64]; } a64_gs_Text_g2;

typedef struct { int64_t e[64]; } a64_i64;

typedef struct { uint8_t e[64]; } a64_b;

struct async_compiler_Env_g14 {
    a64_gs_Text_g2 names_g;
    a64_i64 values_g;
    a64_b mutable_g;
    int64_t count_g;
};

typedef gs_Node_g2 *r_gs_Node_g2 GS_ALIGN1;
typedef struct gs_ImportedFunction_g2 gs_ImportedFunction_g2;
typedef gs_ImportedFunction_g2 *r_gs_ImportedFunction_g2 GS_ALIGN1;
typedef struct async_compiler_Function_g14 async_compiler_Function_g14;
typedef async_compiler_Function_g14 *r_async_compiler_Function_g14 GS_ALIGN1;
typedef gs_Env_g2 *r_gs_Env_g2 GS_ALIGN1;
typedef gs_Value_g2 *r_gs_Value_g2 GS_ALIGN1;
typedef gs_Component_g2 *r_gs_Component_g2 GS_ALIGN1;
typedef uint8_t *r_b GS_ALIGN1;
typedef struct completion_context_Context_g18 completion_context_Context_g18;
typedef struct { uint8_t len; uint8_t e[128]; } l128_u8;

struct completion_context_Context_g18 {
    int32_t mode_g;
    l128_u8 tag_g;
    l128_u8 prefix_g;
    l8192_u8 used_g;
    l128_u8 top_g;
    uint8_t fragment_g;
    int64_t tag_start_g;
    int64_t replace_start_g;
    int64_t replace_end_g;
    uint8_t plain_text_g;
    l128_u8 record_g;
};

typedef completion_context_Context_g18 *r_completion_context_Context_g18 GS_ALIGN1;
typedef struct gs_StreamNode_g2 gs_StreamNode_g2;
struct gs_StreamNode_g2 {
    int32_t kind_g;
    gs_Text_g2 tag_g;
    gs_Text_g2 text_g;
    gs_Text_g2 value_g;
    gs_Text_g2 fallback_g;
    int32_t typ_g;
    uint64_t deps_g;
    int64_t binding_g;
    int64_t parent_g;
    int64_t instance_g;
    int64_t pos_g;
    int32_t reveal_group_g;
    int32_t reveal_order_g;
    int32_t reveal_slot_g;
    int32_t reveal_count_g;
};

typedef struct gs_ViewBinding_g2 gs_ViewBinding_g2;
struct gs_ViewBinding_g2 {
    int64_t instance_g;
    int32_t kind_g;
    gs_Value_g2 value_g;
    int64_t node_g;
    gs_Text_g2 name_g;
    int64_t owner_g;
};

typedef struct gs_KeyedCapacityEstimate_g2 gs_KeyedCapacityEstimate_g2;
struct gs_KeyedCapacityEstimate_g2 {
    int64_t fields_g;
    int64_t groups_g;
    uint8_t known_g;
};

typedef gs_KeyedCapacityEstimate_g2 *r_gs_KeyedCapacityEstimate_g2 GS_ALIGN1;
typedef struct { sl_u8 *data; int64_t len; } sl_sl_u8;

typedef gs_Binding_g2 *r_gs_Binding_g2 GS_ALIGN1;
typedef struct gs_CollectionBinding_g2 gs_CollectionBinding_g2;
typedef gs_CollectionBinding_g2 *r_gs_CollectionBinding_g2 GS_ALIGN1;
typedef struct { gs_Text_g2 *data; int64_t len; } sl_gs_Text_g2;

typedef struct { sl_u8 e[13]; } a13_sl_u8;

typedef struct json_Value_g4 json_Value_g4;
enum {
    json_Value_g4_Null_g_k = 0,
    json_Value_g4_Bool_g_k = 1,
    json_Value_g4_Int_g_k = 2,
    json_Value_g4_Num_g_k = 3,
    json_Value_g4_Str_g_k = 4,
    json_Value_g4_Arr_g_k = 5,
    json_Value_g4_Obj_g_k = 6,
};

typedef struct json_Value_g4_Bool_p json_Value_g4_Bool_p;
struct json_Value_g4_Bool_p {
    uint8_t v_g;
};

typedef struct json_Value_g4_Int_p json_Value_g4_Int_p;
struct json_Value_g4_Int_p {
    int64_t v_g;
};

typedef struct json_Value_g4_Num_p json_Value_g4_Num_p;
struct json_Value_g4_Num_p {
    double v_g;
};

typedef struct json_Value_g4_Str_p json_Value_g4_Str_p;
struct json_Value_g4_Str_p {
    sl_u8 s_g;
};

typedef struct json_Value_g4_Arr_p json_Value_g4_Arr_p;
struct json_Value_g4_Arr_p {
    int64_t count_g;
};

typedef struct json_Value_g4_Obj_p json_Value_g4_Obj_p;
struct json_Value_g4_Obj_p {
    int64_t count_g;
};

struct json_Value_g4 {
    uint8_t tag;
    union {
        json_Value_g4_Bool_p v_Bool_g;
        json_Value_g4_Int_p v_Int_g;
        json_Value_g4_Num_p v_Num_g;
        json_Value_g4_Str_p v_Str_g;
        json_Value_g4_Arr_p v_Arr_g;
        json_Value_g4_Obj_p v_Obj_g;
    } u;
};

typedef json_Node_g4 *r_json_Node_g4 GS_ALIGN1;
struct json_Node_g4 {
    uint32_t next_g;
    uint32_t first_g;
    sl_u8 key_g;
    json_Value_g4 val_g;
};

typedef struct json_Open_g4 json_Open_g4;
struct json_Open_g4 {
    json_Node_g4 * node_g;
    json_Node_g4 * last_g;
    int64_t count_g;
    uint8_t is_obj_g;
};

typedef struct { double e[1]; } a1_f64;

typedef gs_u32 *r_u32 GS_ALIGN1;
typedef gs_i32 *r_i32 GS_ALIGN1;
typedef struct { gs_Text_g2 e[7]; } a7_gs_Text_g2;

typedef struct { uint32_t e[8]; } a8_u32;

typedef struct gs_ImportedEnumMember_g2 gs_ImportedEnumMember_g2;
struct gs_ImportedEnumMember_g2 {
    gs_Text_g2 name_g;
    int32_t typ_g;
    int64_t value_g;
    gs_Text_g2 origin_file_g;
    int64_t origin_line_g;
    int64_t origin_character_g;
    int64_t origin_name_units_g;
};

typedef struct gs_ImportedEnum_g2 gs_ImportedEnum_g2;
struct gs_ImportedEnum_g2 {
    gs_Text_g2 name_g;
    int32_t typ_g;
    gs_List_g2 members_g;
    gs_Text_g2 origin_file_g;
    int64_t origin_line_g;
    int64_t origin_character_g;
    int64_t origin_name_units_g;
    uint8_t server_only_g;
};

typedef struct { int32_t e[8]; } a8_i32;

typedef struct gs_ImportedRecordFieldOrigin_g2 gs_ImportedRecordFieldOrigin_g2;
struct gs_ImportedRecordFieldOrigin_g2 {
    int64_t line_g;
    int64_t character_g;
};

typedef struct gs_Edge_g2 gs_Edge_g2;
struct gs_Edge_g2 {
    int64_t value_g;
    int64_t next_g;
};

typedef struct gs_RecordType_g2 gs_RecordType_g2;
struct gs_RecordType_g2 {
    gs_Text_g2 name_g;
    gs_List_g2 fields_g;
    gs_Text_g2 origin_file_g;
    int64_t name_pos_g;
};

typedef struct gs_ImportedRecord_g2 gs_ImportedRecord_g2;
struct gs_ImportedRecord_g2 {
    gs_Text_g2 name_g;
    gs_Text_g2 foreign_g;
    int32_t typ_g;
    a8_i32 text_caps_g;
    int64_t field_base_g;
    int64_t field_count_g;
    gs_Text_g2 origin_file_g;
    int64_t origin_line_g;
    int64_t origin_character_g;
    int64_t origin_name_units_g;
};

struct gs_ImportedFunction_g2 {
    gs_Text_g2 name_g;
    gs_Text_g2 module_g;
    int32_t arity_g;
    int32_t result_g;
    gs_Text_g2 foreign_result_g;
    gs_Text_g2 adapter_g;
    gs_Text_g2 origin_file_g;
    int64_t origin_line_g;
    int64_t origin_character_g;
    int64_t origin_name_units_g;
    int64_t parameter_base_g;
};

typedef struct gs_ImportedModule_g2 gs_ImportedModule_g2;
struct gs_ImportedModule_g2 {
    gs_Text_g2 alias_g;
    gs_Text_g2 path_g;
    uint8_t native_only_g;
};

typedef struct { uint8_t len; int64_t e[144]; } l144_i64;

typedef struct gs_ResourceContract_g2 gs_ResourceContract_g2;
struct gs_ResourceContract_g2 {
    gs_Text_g2 name_g;
    gs_ResourceOperation_g2 issuer_g;
    gs_ResourceOperation_g2 inspect_g;
    gs_ResourceOperation_g2 consume_g;
    gs_ResourceOperation_g2 cleanup_g;
};

typedef a64_u8 *r_a64_u8 GS_ALIGN1;
typedef struct resource_analysis_State_g17 resource_analysis_State_g17;
typedef struct resource_analysis_Binding_g17 resource_analysis_Binding_g17;
struct resource_analysis_Binding_g17 {
    gs_Text_g2 name_g;
    gs_Text_g2 contract_g;
    int32_t identity_g;
    uint8_t consumed_g;
    uint8_t live_g;
};

typedef struct { resource_analysis_Binding_g17 e[128]; } a128_resource_analysis_Binding_g17;

struct resource_analysis_State_g17 {
    a128_resource_analysis_Binding_g17 bindings_g;
    int32_t count_g;
    int32_t next_identity_g;
    resource_analysis_Result_g17 result_g;
    gs_rhdr visited_g;
};

typedef struct gs_Decl_g2 gs_Decl_g2;
struct gs_Decl_g2 {
    int32_t kind_g;
    gs_Text_g2 name_g;
    gs_Text_g2 setter_g;
    int32_t param_type_g;
    int64_t expression_g;
    gs_List_g2 body_g;
    int64_t name_pos_g;
};

struct async_compiler_Function_g14 {
    gs_Text_g2 name_g;
    int64_t parameter_base_g;
    int32_t result_type_g;
    int64_t result_type_pos_g;
    int64_t result_type_end_g;
    int64_t arity_g;
    int64_t public_arity_g;
    uint8_t context_g;
    uint8_t async_g;
    uint8_t external_g;
    uint8_t server_g;
    uint8_t server_only_g;
    uint8_t mutation_g;
    gs_List_g2 body_g;
    int64_t pos_g;
    int64_t name_pos_g;
    gs_Text_g2 file_g;
    gs_Text_g2 source_g;
    int64_t first_g;
    int64_t count_g;
    int64_t start_g;
    int64_t end_g;
    gs_List_g2 sync_body_g;
};

typedef struct async_compiler_Instruction_g14 async_compiler_Instruction_g14;
struct async_compiler_Instruction_g14 {
    int32_t kind_g;
    int64_t expression_g;
    int64_t target_g;
    int64_t aux_g;
    int64_t member_base_g;
    int64_t member_count_g;
    int64_t begin_g;
    int64_t end_g;
    int64_t range_end_g;
    int64_t limit_g;
    uint8_t ranged_g;
    uint8_t while_loop_g;
    uint8_t replace_g;
    uint8_t subtract_g;
    uint8_t multiply_g;
};

typedef struct { sl_u8 e[7]; } a7_sl_u8;

typedef struct gs_ActionTarget_g2 gs_ActionTarget_g2;
struct gs_ActionTarget_g2 {
    int64_t field_g;
    int64_t pending_g;
};

typedef struct gs_Field_g2 gs_Field_g2;
struct gs_Field_g2 {
    int64_t instance_g;
    gs_Text_g2 name_g;
    int32_t kind_g;
    gs_Value_g2 value_g;
    int64_t owner_g;
};

typedef struct gs_BoundCallback_g2 gs_BoundCallback_g2;
struct gs_BoundCallback_g2 {
    gs_Text_g2 name_g;
    gs_Text_g2 param_g;
    int32_t param_type_g;
    int32_t result_type_g;
    gs_List_g2 body_g;
    gs_Env_g2 env_g;
    int64_t owner_g;
};

typedef struct gs_ProjectionBounds_g2 gs_ProjectionBounds_g2;
struct gs_ProjectionBounds_g2 {
    int64_t source_g;
    int64_t index_g;
    int64_t left_g;
    int64_t right_g;
    int64_t origin_g;
};

typedef struct { sl_u8 e[47]; } a47_sl_u8;

typedef struct completion_context_Open_g18 completion_context_Open_g18;
struct completion_context_Open_g18 {
    l128_u8 name_g;
    int64_t start_g;
    uint8_t fragment_g;
    uint8_t void_g;
};

typedef struct { completion_context_Open_g18 e[64]; } a64_completion_context_Open_g18;

typedef struct { int64_t e[256]; } a256_i64;

typedef struct { sl_u8 e[54]; } a54_sl_u8;

typedef struct { sl_u8 e[26]; } a26_sl_u8;

typedef struct { sl_u8 e[9]; } a9_sl_u8;

typedef struct { uint16_t len; uint8_t e[256]; } l256_u8;

typedef struct { sl_u8 e[17]; } a17_sl_u8;

typedef struct gs_KeyFunction_g2 gs_KeyFunction_g2;
struct gs_KeyFunction_g2 {
    gs_Text_g2 name_g;
    gs_Text_g2 param_g;
    int32_t record_g;
    int64_t expression_g;
    int32_t result_g;
};

typedef struct gs_Instance_g2 gs_Instance_g2;
struct gs_Instance_g2 {
    gs_Text_g2 name_g;
    gs_Env_g2 props_g;
    int64_t parent_g;
    int64_t branch_g;
    int64_t loading_g;
    int64_t errored_g;
    uint8_t error_fallback_g;
};

typedef struct gs_LifecycleHook_g2 gs_LifecycleHook_g2;
struct gs_LifecycleHook_g2 {
    int32_t kind_g;
    gs_Text_g2 body_g;
    uint64_t writes_g;
    int64_t owner_g;
    int64_t pos_g;
    uint8_t initial_g;
    gs_Node_g2 origin_g;
};

typedef struct gs_CallbackScope_g2 gs_CallbackScope_g2;
struct gs_CallbackScope_g2 {
    int64_t declaration_g;
    int64_t instance_g;
    gs_Env_g2 env_g;
    int64_t owner_g;
};

typedef struct gs_Effect_g2 gs_Effect_g2;
struct gs_Effect_g2 {
    int64_t instance_g;
    gs_Value_g2 trigger_g;
    gs_Text_g2 body_g;
    int64_t owner_g;
    gs_Text_g2 apply_g;
    int64_t cleanup_start_g;
    int64_t cleanup_count_g;
    int64_t cleanup_arg_start_g;
};

typedef struct gs_RefSlot_g2 gs_RefSlot_g2;
struct gs_RefSlot_g2 {
    gs_Text_g2 name_g;
    gs_Text_g2 interface_name_g;
    int64_t node_g;
};

typedef struct gs_AsyncSignal_g2 gs_AsyncSignal_g2;
struct gs_AsyncSignal_g2 {
    int64_t field_g;
    int64_t function_g;
    gs_Value_g2 argument_g;
    int64_t otherwise_g;
    gs_Value_g2 other_argument_g;
    gs_Value_g2 selector_g;
};

typedef struct gs_Event_g2 gs_Event_g2;
struct gs_Event_g2 {
    int64_t instance_g;
    gs_List_g2 instructions_g;
    int64_t owner_g;
    int32_t payload_g;
    int64_t preview_start_g;
    int64_t preview_count_g;
    int64_t lifecycle_count_g;
};

typedef struct gs_Instruction_g2 gs_Instruction_g2;
struct gs_Instruction_g2 {
    int64_t field_g;
    gs_Text_g2 code_g;
    int32_t kind_g;
    uint8_t inline_flush_g;
};

typedef struct gs_ChildSlot_g2 gs_ChildSlot_g2;
struct gs_ChildSlot_g2 {
    gs_List_g2 tree_g;
    gs_Env_g2 env_g;
    int64_t component_g;
    int64_t lexical_instance_g;
    int64_t depth_g;
    uint8_t attached_g;
    uint8_t optional_g;
};

typedef struct gs_SelectedProjection_g2 gs_SelectedProjection_g2;
struct gs_SelectedProjection_g2 {
    int64_t source_g;
    int64_t index_g;
};

typedef struct { uint8_t e[1]; } a0_u8;

typedef struct { int64_t e[10]; } a10_i64;

typedef struct { sl_u8 e[36]; } a36_sl_u8;

typedef struct gs_ConditionalBranch_g2 gs_ConditionalBranch_g2;
struct gs_ConditionalBranch_g2 {
    gs_Value_g2 condition_g;
    uint8_t keyed_g;
    gs_Value_g2 key_g;
    int64_t parent_g;
    int64_t first_g;
    int64_t end_g;
    gs_Text_g2 html_g;
};

typedef struct gs_ErrorBoundary_g2 gs_ErrorBoundary_g2;
struct gs_ErrorBoundary_g2 {
    int64_t parent_g;
    int64_t first_g;
    int64_t end_g;
    int64_t branch_g;
    gs_Text_g2 html_g;
    gs_Text_g2 fallback_g;
    int64_t fallback_first_g;
    int64_t fallback_end_g;
    int64_t loading_g;
};

typedef struct gs_RevealGroup_g2 gs_RevealGroup_g2;
typedef struct { int64_t e[8]; } a8_i64;

struct gs_RevealGroup_g2 {
    int64_t parent_g;
    int32_t order_g;
    uint8_t collapsed_g;
    a8_i64 members_g;
    int64_t count_g;
};

typedef struct gs_LoadingBoundary_g2 gs_LoadingBoundary_g2;
struct gs_LoadingBoundary_g2 {
    int64_t first_g;
    int64_t end_g;
    int64_t branch_g;
    int64_t parent_g;
    gs_Text_g2 html_g;
    gs_Text_g2 fallback_g;
    int64_t errored_g;
};

typedef struct gs_KeyedGroup_g2 gs_KeyedGroup_g2;
typedef struct { gs_Text_g2 e[8]; } a8_gs_Text_g2;

struct gs_KeyedGroup_g2 {
    gs_Value_g2 source_g;
    gs_Text_g2 key_g;
    gs_Text_g2 key_expr_g;
    int32_t typ_g;
    int32_t key_type_g;
    int64_t capacity_g;
    int64_t parent_owner_g;
    a8_i64 items_g;
    a8_gs_Text_g2 rows_g;
};

typedef struct gs_HeadMeta_g2 gs_HeadMeta_g2;
struct gs_HeadMeta_g2 {
    gs_Text_g2 attr_g;
    gs_Text_g2 key_g;
    gs_Text_g2 content_g;
};

typedef struct gs_ActionCall_g2 gs_ActionCall_g2;
struct gs_ActionCall_g2 {
    int64_t target_g;
    int64_t function_g;
    int64_t argument_base_g;
    int32_t arity_g;
    int64_t event_g;
    int64_t source_g;
};

typedef struct { sl_u8 e[3]; } a3_sl_u8;

typedef struct { uint8_t e[8192]; } a8192_u8;

typedef struct { uint8_t e[1048576]; } a1048576_u8;

typedef struct { uint8_t e[524288]; } a524288_u8;

typedef struct { sl_u8 e[5]; } a5_sl_u8;

typedef struct gs_CollectionRootMemo_g2 gs_CollectionRootMemo_g2;
struct gs_CollectionRootMemo_g2 {
    gs_Text_g2 name_g;
    gs_Text_g2 index_g;
    gs_Text_g2 field_g;
    int32_t typ_g;
};

typedef struct gs_CollectionEvent_g2 gs_CollectionEvent_g2;
struct gs_CollectionEvent_g2 {
    int64_t handler_g;
    gs_Env_g2 env_g;
    uint8_t row_g;
    int64_t node_g;
    gs_List_g2 actions_g;
    uint8_t error_reset_g;
};

typedef struct gs_CollectionRowHook_g2 gs_CollectionRowHook_g2;
struct gs_CollectionRowHook_g2 {
    gs_Text_g2 body_g;
    int32_t kind_g;
    uint8_t initial_g;
    int64_t required_g;
    uint8_t reads_async_g;
};

typedef struct gs_CollectionEventHook_g2 gs_CollectionEventHook_g2;
struct gs_CollectionEventHook_g2 {
    int64_t event_g;
    int64_t edge_g;
    int64_t hook_g;
};

struct gs_CollectionBinding_g2 {
    int64_t expression_g;
    gs_Env_g2 env_g;
    uint8_t row_g;
    int64_t node_g;
    gs_Text_g2 attribute_g;
    gs_Text_g2 path_g;
    gs_Text_g2 tag_g;
    int32_t async_kind_g;
};

typedef struct { gs_Binding_g2 *data; int64_t len; } sl_gs_Binding_g2;

typedef struct gs_CollectionLocal_g2 gs_CollectionLocal_g2;
struct gs_CollectionLocal_g2 {
    int64_t expression_g;
    gs_Env_g2 env_g;
    int32_t typ_g;
    uint8_t derived_g;
    uint64_t deps_g;
    uint8_t props_g;
    uint8_t async_g;
    uint8_t async_dependent_g;
};

typedef struct gs_CollectionCallback_g2 gs_CollectionCallback_g2;
struct gs_CollectionCallback_g2 {
    gs_Text_g2 name_g;
    gs_Text_g2 param_g;
    gs_List_g2 body_g;
    int32_t param_type_g;
    int32_t result_type_g;
    int64_t pos_g;
};

typedef struct gs_CollectionRowCleanup_g2 gs_CollectionRowCleanup_g2;
struct gs_CollectionRowCleanup_g2 {
    gs_Text_g2 fields_g;
    gs_Text_g2 setup_g;
    gs_Text_g2 call_g;
};

typedef struct gs_CollectionRowEffect_g2 gs_CollectionRowEffect_g2;
struct gs_CollectionRowEffect_g2 {
    int64_t expression_g;
    gs_Env_g2 env_g;
    int32_t typ_g;
    gs_Text_g2 helper_g;
    int64_t cleanup_start_g;
    int64_t cleanup_count_g;
    uint8_t async_dependent_g;
};

typedef struct gs_CollectionNestedHook_g2 gs_CollectionNestedHook_g2;
struct gs_CollectionNestedHook_g2 {
    int64_t parent_g;
    int64_t edge_g;
    int64_t hook_g;
};

typedef struct gs_CollectionRowSetupCleanup_g2 gs_CollectionRowSetupCleanup_g2;
struct gs_CollectionRowSetupCleanup_g2 {
    gs_Text_g2 fields_g;
    gs_Text_g2 call_g;
};

typedef gs_ActionCall_g2 *r_gs_ActionCall_g2 GS_ALIGN1;
typedef struct { sl_u8 e[2]; } a2_sl_u8;

typedef struct content_Link_g7 content_Link_g7;
struct content_Link_g7 {
    gs_Text_g2 file_g;
    gs_Text_g2 path_g;
};

typedef struct content_Line_g7 content_Line_g7;
struct content_Line_g7 {
    gs_Text_g2 text_g;
    int64_t pos_g;
};

typedef struct content_Meta_g7 content_Meta_g7;
struct content_Meta_g7 {
    gs_Text_g2 name_g;
    gs_Text_g2 value_g;
    int64_t pos_g;
    uint8_t used_g;
    int32_t typ_g;
};

typedef content_Meta_g7 *r_content_Meta_g7 GS_ALIGN1;
typedef struct { gs_RecordType_g2 *data; int64_t len; } sl_gs_RecordType_g2;

typedef gs_u64 *r_u64 GS_ALIGN1;
typedef struct ByteSet_g ByteSet_g;
typedef ByteSet_g *r_ByteSet_g GS_ALIGN1;
typedef struct { uint8_t e[256]; } a256_b;

typedef struct { uint8_t e[3]; } a3_u8;

typedef struct { uint8_t e[16]; } a16_u8;

struct ByteSet_g {
    a256_b members_g;
    uint8_t kind_g;
    uint8_t invert_g;
    a3_u8 bytes_g;
    a16_u8 lo_g;
    a16_u8 hi_g;
};

#pragma pack(pop)

#ifdef __cplusplus
extern "C" {
#endif
void goose_init(int argc, char **argv);
void goose_exit(void);
gs_i32 gandr_frontend_run(void);
#ifdef __cplusplus
}
#endif
