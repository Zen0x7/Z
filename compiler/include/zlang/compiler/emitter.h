/** @file
 * @brief C11 source emitter API.
 */

#ifndef ZLANG_COMPILER_EMITTER_H
#define ZLANG_COMPILER_EMITTER_H

#include "zlang/compiler/ast.h"
#include "zlang/compiler/diagnostics.h"
#include "zlang/compiler/lifetime.h"
#include "zlang/compiler/planner.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ZLANG_EMITTED_SYMBOL_CAPACITY 256U
#define ZLANG_EMITTED_SEQUENCE_CAPACITY 64U
#define ZLANG_EMITTED_LITERAL_CAPACITY 128U
#define ZLANG_EMITTED_USER_TYPE_CAPACITY 64U
#define ZLANG_EMITTED_ENUM_ITEM_CAPACITY 256U
#define ZLANG_EMITTED_COMMENT_CAPACITY 256U
#define ZLANG_EMITTED_CSE_CAPACITY 32U
#define ZLANG_MAX_IDENTIFIED_CONTAINERS 64U
#define ZLANG_MAX_IDENTIFIED_FIELDS 256U
#define ZLANG_MAX_ARRAY_SPECIALIZATIONS 32U
#define ZLANG_EMITTED_ARRAY_HELPER_CAPACITY 128U
#define ZLANG_EMITTED_NAME_CAPACITY 96U

/* The emitter owns no memory. The caller supplies the output buffer and the
   diagnostic sink, which keeps the compiler core free of hidden state. */

typedef struct zlang_emitted_symbol_t {
    const char *source_name_;
    const char *type_name_;
    char view_element_[ZLANG_GENERIC_NAME_CAPACITY];
    char generated_name_[ZLANG_EMITTED_NAME_CAPACITY];
    char storage_name_[ZLANG_EMITTED_NAME_CAPACITY];
    uint32_t capacity_;
    bool has_explicit_capacity_;
    bool is_sequence_;
    bool is_element_heap_;
    bool is_heap_handle_;
    bool is_shared_heap_;
    bool is_weak_heap_;
    bool is_reference_;
    bool is_array_;
    uint32_t array_rank_;
    uint32_t array_extents_[ZLANG_ARRAY_MAX_RANK];
} zlang_emitted_symbol_t;

typedef struct zlang_emitted_sequence_t {
    const zlang_ast_statement_t *statement_;
    char type_name_[ZLANG_EMITTED_NAME_CAPACITY];
    char capacity_macro_[ZLANG_EMITTED_NAME_CAPACITY];
    char element_macro_[ZLANG_EMITTED_NAME_CAPACITY];
    char length_macro_[ZLANG_EMITTED_NAME_CAPACITY];
    char extent_macros_[ZLANG_ARRAY_MAX_RANK][ZLANG_EMITTED_NAME_CAPACITY];
} zlang_emitted_sequence_t;

typedef struct zlang_emitted_literal_t {
    size_t expression_index_;
    size_t primary_expression_index_;
    char data_name_[ZLANG_EMITTED_NAME_CAPACITY];
    char view_name_[ZLANG_EMITTED_NAME_CAPACITY];
    char length_macro_[ZLANG_EMITTED_NAME_CAPACITY];
    bool is_primary_;
} zlang_emitted_literal_t;

typedef struct zlang_emitted_capacity_t {
    const zlang_ast_statement_t *statement_;
    char macro_[ZLANG_EMITTED_NAME_CAPACITY];
} zlang_emitted_capacity_t;

typedef struct zlang_emitted_user_type_t {
    const zlang_ast_statement_t *statement_;
    char type_name_[ZLANG_EMITTED_NAME_CAPACITY];
} zlang_emitted_user_type_t;

typedef struct zlang_emitted_user_result_t {
    const char *name_;
    const char *payload_name_;
    char type_name_[ZLANG_EMITTED_NAME_CAPACITY];
    char dump_name_[ZLANG_EMITTED_NAME_CAPACITY];
} zlang_emitted_user_result_t;

typedef struct zlang_emitted_enum_item_t {
    const char *source_name_;
    const char *type_name_;
    char generated_name_[ZLANG_EMITTED_NAME_CAPACITY];
} zlang_emitted_enum_item_t;

typedef struct zlang_array_specialization_t {
    size_t function_statement_;
    const char *type_name_;
    uint32_t rank_;
    uint32_t extents_[ZLANG_ARRAY_MAX_RANK];
    bool is_element_heap_;
    bool is_outer_heap_;
} zlang_array_specialization_t;

/* A type helper is emitted only when a call site asks for it, so the collecting pass records the
   request and the emitting pass honours it. */
typedef struct zlang_requested_type_helper_t {
    char type_name_[ZLANG_EMITTED_NAME_CAPACITY];
    bool destroy_;
    bool clone_;
} zlang_requested_type_helper_t;

typedef struct zlang_emitted_array_helper_t {
    char name_[ZLANG_EMITTED_NAME_CAPACITY];
    char type_name_[ZLANG_EMITTED_NAME_CAPACITY];
    uint32_t rank_;
    bool is_set_;
} zlang_emitted_array_helper_t;

typedef struct zlang_identified_field_t {
    const zlang_ast_statement_t *statement_;
    char name_[ZLANG_EMITTED_NAME_CAPACITY];
    char c_type_[ZLANG_EMITTED_NAME_CAPACITY];
    char storage_name_[ZLANG_EMITTED_NAME_CAPACITY];
    bool has_storage_;
} zlang_identified_field_t;

typedef struct zlang_identified_container_t {
    const char *source_name_;
    char type_name_[ZLANG_EMITTED_NAME_CAPACITY];
    char variable_name_[ZLANG_EMITTED_NAME_CAPACITY];
    char signature_[ZLANG_EMITTED_NAME_CAPACITY];
    bool is_thread_local_;
    size_t field_start_;
    size_t field_count_;
} zlang_identified_container_t;

typedef struct zlang_emitted_function_t {
    const zlang_ast_statement_t *statement_;
    const zlang_array_specialization_t *specialization_;
    char generated_name_[ZLANG_EMITTED_NAME_CAPACITY];
    uint32_t move_mask_;
    bool returns_handle_;
    bool needs_state_;
} zlang_emitted_function_t;

typedef struct zlang_emitter_t {
    char *buffer_;
    size_t capacity_;
    size_t length_;
    zlang_diagnostics_t *diagnostics_;
    const zlang_memory_plan_t *plan_;
    uint32_t next_index_;
    uint32_t specialization_limit_;
    bool specialization_growth_;
    zlang_emitted_symbol_t emitted_symbols_[ZLANG_EMITTED_SYMBOL_CAPACITY];
    size_t emitted_symbol_count_;
    size_t active_symbol_count_;
    zlang_emitted_sequence_t emitted_sequences_[ZLANG_EMITTED_SEQUENCE_CAPACITY];
    size_t emitted_sequence_count_;
    zlang_emitted_literal_t emitted_literals_[ZLANG_EMITTED_LITERAL_CAPACITY];
    size_t emitted_literal_count_;
    zlang_emitted_capacity_t emitted_capacities_[ZLANG_EMITTED_SEQUENCE_CAPACITY];
    size_t emitted_capacity_count_;
    zlang_emitted_user_type_t emitted_user_types_[ZLANG_EMITTED_USER_TYPE_CAPACITY];
    size_t emitted_user_type_count_;
    zlang_emitted_user_result_t emitted_user_results_[ZLANG_EMITTED_USER_TYPE_CAPACITY];
    size_t emitted_user_result_count_;
    zlang_emitted_enum_item_t emitted_enum_items_[ZLANG_EMITTED_ENUM_ITEM_CAPACITY];
    size_t emitted_enum_item_count_;
    size_t cse_expression_indices_[ZLANG_EMITTED_CSE_CAPACITY];
    char cse_names_[ZLANG_EMITTED_CSE_CAPACITY][ZLANG_EMITTED_NAME_CAPACITY];
    size_t cse_count_;
    size_t cse_pointer_indices_[ZLANG_EMITTED_CSE_CAPACITY];
    char cse_pointer_names_[ZLANG_EMITTED_CSE_CAPACITY][ZLANG_EMITTED_NAME_CAPACITY];
    const char *cse_pointer_base_names_[ZLANG_EMITTED_CSE_CAPACITY];
    const char *cse_pointer_dependency_names_[ZLANG_EMITTED_CSE_CAPACITY];
    size_t cse_pointer_count_;
    bool emitted_comments_[ZLANG_EMITTED_COMMENT_CAPACITY];
    bool emit_comments_;
    bool emit_timing_;
    bool emit_dump_;
    bool force_timing_;
    bool force_dump_;
    /* A parameter may state a shape that no declaration in the program uses, so the shape needs a
       stable statement to hang its typedef on. */
    zlang_ast_statement_t parameter_shapes_[ZLANG_EMITTED_SEQUENCE_CAPACITY];
    char parameter_shape_names_[ZLANG_EMITTED_SEQUENCE_CAPACITY][ZLANG_EMITTED_NAME_CAPACITY];
    size_t parameter_shape_count_;
    zlang_requested_type_helper_t requested_type_helpers_[ZLANG_EMITTED_ARRAY_HELPER_CAPACITY];
    size_t requested_type_helper_count_;
    zlang_emitted_array_helper_t requested_array_helpers_[ZLANG_EMITTED_ARRAY_HELPER_CAPACITY];
    size_t requested_array_helper_count_;
    bool collecting_array_helpers_;
    zlang_emitted_function_t *emitted_functions_;
    size_t emitted_function_capacity_;
    size_t emitted_function_count_;
    zlang_array_specialization_t array_specializations_[ZLANG_MAX_ARRAY_SPECIALIZATIONS];
    size_t array_specialization_count_;
    const zlang_array_specialization_t *active_specialization_;
    zlang_identified_container_t identified_containers_[ZLANG_MAX_IDENTIFIED_CONTAINERS];
    size_t identified_container_count_;
    zlang_identified_field_t identified_fields_[ZLANG_MAX_IDENTIFIED_FIELDS];
    size_t identified_field_count_;
    bool uses_stateful_std_;
    bool in_function_;
    bool in_move_declaration_;
    bool has_explicit_main_;
    bool wrote_entry_point_;
    /* Set while emitting an initializer that binds the handle a heap field points at. */
    bool emit_field_handle_;
    const zlang_lifetime_plan_t *lifetime_;
    const zlang_program_t *program_;
    const zlang_ast_statement_t *current_struct_;
    const char *current_return_type_;
    const char *current_return_storage_name_;
    const char *current_move_destination_;
    const char *current_move_source_;
    char current_move_aliases_[16][ZLANG_EMITTED_NAME_CAPACITY];
    size_t current_move_alias_count_;
    const char *current_clone_c_type_;
    uint32_t current_return_capacity_;
    zlang_result_category_t current_result_category_;
    uint32_t current_move_mask_;
    bool current_heap_return_;
    const char *current_heap_result_dest_;
    const char *current_self_name_;
    bool current_self_is_pointer_;
    char activated_macros_[ZLANG_EMITTED_SYMBOL_CAPACITY][ZLANG_EMITTED_NAME_CAPACITY];
    size_t activated_macro_count_;
    char match_binding_names_[16][ZLANG_EMITTED_NAME_CAPACITY];
    char match_binding_exprs_[16][ZLANG_EMITTED_NAME_CAPACITY * 2U];
    const char *match_binding_types_[16];
    size_t match_binding_count_;
    const char *bootstrap_header_;
} zlang_emitter_t;

void zlang_emitter_set_lifetime(zlang_emitter_t *emitter, const zlang_lifetime_plan_t *plan);
void zlang_emitter_set_specialization_limit(zlang_emitter_t *emitter, uint32_t limit, bool growth);
void zlang_emitter_set_bootstrap_header(zlang_emitter_t *emitter, const char *header);
void zlang_emitter_destroy(zlang_emitter_t *emitter);

void zlang_emitter_init(zlang_emitter_t *emitter, char *buffer, size_t capacity,
                        zlang_diagnostics_t *diagnostics, const zlang_memory_plan_t *plan);

bool zlang_emit_program(const zlang_program_t *program, zlang_emitter_t *emitter);

#endif /* ZLANG_COMPILER_EMITTER_H */
