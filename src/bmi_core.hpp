#pragma once

#include <cctype>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <string>

namespace bmi_core {

inline std::string to_lower(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

inline std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

inline std::string format_double(double val, int precision = 2) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << val;
    return oss.str();
}

struct BmiEvaluation {
    bool ok = false;
    std::string error;
    double weight_kg = 0.0;
    double height_cm = 0.0;
    double bmi = 0.0;
    std::string standard = "asia";
    std::string level_key;
    std::string category_th;
    std::string category_en;
    std::string risk_th;
    std::string advice_th;
    std::string color_hex;
    double ideal_min_kg = 0.0;
    double ideal_max_kg = 0.0;
    double weight_diff_kg = 0.0;
};

inline BmiEvaluation evaluate_bmi(double weight_kg, double height_cm, const std::string& standard_input) {
    BmiEvaluation res;
    if (!std::isfinite(weight_kg) || !std::isfinite(height_cm) ||
        weight_kg < 10.0 || weight_kg > 500.0 ||
        height_cm < 50.0 || height_cm > 270.0) {
        res.ok = false;
        res.error = "กรุณากรอกน้ำหนัก (10 - 500 กก.) และส่วนสูง (50 - 270 ซม.) ให้ถูกต้อง";
        return res;
    }

    std::string std_mode = (to_lower(standard_input) == "who") ? "who" : "asia";
    double height_m = height_cm / 100.0;
    double bmi = weight_kg / (height_m * height_m);
    double bmi_rounded = std::round(bmi * 100.0) / 100.0;

    res.ok = true;
    res.weight_kg = weight_kg;
    res.height_cm = height_cm;
    res.bmi = bmi_rounded;
    res.standard = std_mode;

    double normal_max_bmi = (std_mode == "who") ? 24.9 : 22.9;
    res.ideal_min_kg = std::round((18.5 * height_m * height_m) * 10.0) / 10.0;
    res.ideal_max_kg = std::round((normal_max_bmi * height_m * height_m) * 10.0) / 10.0;

    if (weight_kg < res.ideal_min_kg) {
        res.weight_diff_kg = std::round((res.ideal_min_kg - weight_kg) * 10.0) / 10.0;
    } else if (weight_kg > res.ideal_max_kg) {
        res.weight_diff_kg = std::round((res.ideal_max_kg - weight_kg) * 10.0) / 10.0;
    } else {
        res.weight_diff_kg = 0.0;
    }

    if (std_mode == "asia") {
        if (bmi < 18.5) {
            res.level_key = "underweight";
            res.category_th = "น้ำหนักน้อย / ผอม";
            res.category_en = "Underweight";
            res.risk_th = "เสี่ยงต่อภาวะขาดสารอาหารและภูมิคุ้มกันต่ำ";
            res.advice_th = "ควรรับประทานอาหารให้ครบ 5 หมู่ เพิ่มโปรตีนและพลังงานที่มีประโยชน์ ร่วมกับออกกำลังกายแบบฝึกกล้ามเนื้อ";
            res.color_hex = "#38bdf8";
        } else if (bmi < 23.0) {
            res.level_key = "normal";
            res.category_th = "ปกติ (สุขภาพดี)";
            res.category_en = "Normal";
            res.risk_th = "ความเสี่ยงโรคเรื้อรังต่ำ";
            res.advice_th = "น้ำหนักอยู่ในเกณฑ์เหมาะสมตามมาตรฐานเอเชีย รักษาพฤติกรรมการกินและการออกกำลังกายสม่ำเสมอ";
            res.color_hex = "#22c55e";
        } else if (bmi < 25.0) {
            res.level_key = "overweight";
            res.category_th = "ท้วม / น้ำหนักเกิน";
            res.category_en = "Overweight";
            res.risk_th = "เริ่มมีความเสี่ยงโรคเบาหวานและความดันโลหิตสูง";
            res.advice_th = "ควรลดอาหารหวาน มัน เค็ม เพิ่มผักผลไม้ และออกกำลังกายแบบคาร์ดิโออย่างน้อย 150 นาที/สัปดาห์";
            res.color_hex = "#eab308";
        } else if (bmi < 30.0) {
            res.level_key = "obese1";
            res.category_th = "อ้วนระดับ 1";
            res.category_en = "Obese Class I";
            res.risk_th = "มีความเสี่ยงปานกลางถึงสูงต่อโรคหัวใจและเบาหวาน";
            res.advice_th = "ควรควบคุมแคลอรีอย่างจริงจัง เลือกอาหารโปรตีนสูงไขมันต่ำ และออกกำลังกายสม่ำเสมอ 4-5 วัน/สัปดาห์";
            res.color_hex = "#f97316";
        } else {
            res.level_key = "obese2";
            res.category_th = "อ้วนระดับ 2 (อ้วนมาก)";
            res.category_en = "Obese Class II";
            res.risk_th = "มีความเสี่ยงสูงมากต่อโรคแทรกซ้อนทางเมตาบอลิซึมและข้อเข่า";
            res.advice_th = "แนะนำให้ปรึกษาแพทย์หรือนักโภชนาการเพื่อวางแผนลดน้ำหนักอย่างปลอดภัยและยั่งยืน";
            res.color_hex = "#ef4444";
        }
    } else {
        if (bmi < 18.5) {
            res.level_key = "underweight";
            res.category_th = "น้ำหนักน้อย / ผอม";
            res.category_en = "Underweight";
            res.risk_th = "เสี่ยงต่อภาวะขาดสารอาหาร";
            res.advice_th = "ควรเพิ่มสารอาหารและพลังงานจากแหล่งอาหารที่มีคุณภาพ พร้อมออกกำลังกายเสริมกล้ามเนื้อ";
            res.color_hex = "#38bdf8";
        } else if (bmi < 25.0) {
            res.level_key = "normal";
            res.category_th = "ปกติ (สุขภาพดี)";
            res.category_en = "Normal";
            res.risk_th = "ความเสี่ยงโรคเรื้อรังต่ำ";
            res.advice_th = "น้ำหนักอยู่ในเกณฑ์ปกติตามมาตรฐาน WHO ดูแลสมดุลอาหารและการออกกำลังกายต่อไป";
            res.color_hex = "#22c55e";
        } else if (bmi < 30.0) {
            res.level_key = "overweight";
            res.category_th = "น้ำหนักเกิน";
            res.category_en = "Overweight";
            res.risk_th = "เริ่มมีความเสี่ยงต่อโรคหัวใจและเบาหวาน";
            res.advice_th = "ควรควบคุมปริมาณอาหาร ลดน้ำตาลและไขมันอิ่มตัว และออกกำลังกายสม่ำเสมอ";
            res.color_hex = "#eab308";
        } else if (bmi < 35.0) {
            res.level_key = "obese1";
            res.category_th = "อ้วนระดับ 1";
            res.category_en = "Obese Class I";
            res.risk_th = "ความเสี่ยงสูงต่อโรคความดันโลหิตสูงและไขมันในเลือด";
            res.advice_th = "ควรปรับพฤติกรรมการรับประทานอาหารและออกกำลังกายอย่างต่อเนื่อง";
            res.color_hex = "#f97316";
        } else {
            res.level_key = "obese2";
            res.category_th = "อ้วนระดับ 2 ขึ้นไป";
            res.category_en = "Obese Class II+";
            res.risk_th = "ความเสี่ยงสูงมากต่อโรคแทรกซ้อน";
            res.advice_th = "แนะนำให้ปรึกษาแพทย์ผู้เชี่ยวชาญเพื่อวางแผนดูแลน้ำหนักอย่างเหมาะสม";
            res.color_hex = "#ef4444";
        }
    }

    return res;
}

inline std::string build_bmi_json(const BmiEvaluation& e) {
    std::ostringstream oss;
    if (!e.ok) {
        oss << "{\"ok\":false,\"error\":\"" << json_escape(e.error) << "\"}";
        return oss.str();
    }
    oss << "{"
        << "\"ok\":true,"
        << "\"weightKg\":" << format_double(e.weight_kg, 1) << ","
        << "\"heightCm\":" << format_double(e.height_cm, 1) << ","
        << "\"bmi\":" << format_double(e.bmi, 2) << ","
        << "\"standard\":\"" << json_escape(e.standard) << "\","
        << "\"levelKey\":\"" << json_escape(e.level_key) << "\","
        << "\"categoryTh\":\"" << json_escape(e.category_th) << "\","
        << "\"categoryEn\":\"" << json_escape(e.category_en) << "\","
        << "\"riskTh\":\"" << json_escape(e.risk_th) << "\","
        << "\"adviceTh\":\"" << json_escape(e.advice_th) << "\","
        << "\"color\":\"" << json_escape(e.color_hex) << "\","
        << "\"idealMinKg\":" << format_double(e.ideal_min_kg, 1) << ","
        << "\"idealMaxKg\":" << format_double(e.ideal_max_kg, 1) << ","
        << "\"weightDiffKg\":" << format_double(e.weight_diff_kg, 1)
        << "}";
    return oss.str();
}

} // namespace bmi_core
