#include "bmi_core.hpp"

#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define WASM_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define WASM_EXPORT
#endif

extern "C" {

WASM_EXPORT const char* calculate_bmi_json(double weight_kg, double height_cm, const char* standard) {
    static std::string result_buffer;
    std::string std_str = (standard != nullptr) ? standard : "asia";
    bmi_core::BmiEvaluation eval = bmi_core::evaluate_bmi(weight_kg, height_cm, std_str);
    result_buffer = bmi_core::build_bmi_json(eval);
    return result_buffer.c_str();
}

}
