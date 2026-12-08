#pragma once
#include <vector>
#include <map>
#include <string>
#include <sstream>
#include <iomanip>
#include <locale>
#include <cmath>
#include <stdexcept>
namespace TaskVariant {
constexpr size_t MAX_SIZE = 10000;
struct Input { std::vector<double> data; std::string error; };
struct Output { size_t sample_size=0, max_frequency=0; std::vector<double> modes; std::string distribution_type; };
// Restricted JSON contract: exactly one field, data, with numeric array.
inline Input parse(const std::string& body) {
    Input in;
    size_t i = 0;
    auto space = [&] { while (i < body.size() &&
        std::string(" \t\r\n").find(body[i]) != std::string::npos) ++i; };
    auto take = [&](char c) {
        space();
        if (i < body.size() && body[i] == c) { ++i; return true; }
        return false;
    };
    auto fail = [&](const char* msg) { in.error = msg; return in; };
    auto digit = [&] { return i < body.size() && body[i] >= '0' && body[i] <= '9'; };
    if (!take('{')) return fail("Expected object");
    space();
    if (body.compare(i, 6, "\"data\"") != 0) return fail("Expected data field");
    i += 6;
    if (!take(':') || !take('[')) return fail("Expected data array");
    if (!take(']')) {
        while (true) {
            space();
            size_t start = i;
            if (i < body.size() && body[i] == '-') ++i;
            if (!digit()) return fail("Invalid number");
            if (body[i] == '0') ++i;
            else while (digit()) ++i;
            if (i < body.size() && body[i] == '.') {
                ++i;
                if (!digit()) return fail("Invalid fraction");
                while (digit()) ++i;
            }
            if (i < body.size() && (body[i] == 'e' || body[i] == 'E')) {
                ++i;
                if (i < body.size() && (body[i] == '+' || body[i] == '-')) ++i;
                if (!digit()) return fail("Invalid exponent");
                while (digit()) ++i;
            }
            std::istringstream stream(body.substr(start, i - start));
            stream.imbue(std::locale::classic());
            double x;
            if (!(stream >> x) || !std::isfinite(x)) return fail("Number out of range");
            in.data.push_back(x == 0 ? 0 : x);
            if (in.data.size() > MAX_SIZE) return fail("Too many observations");
            if (take(']')) break;
            if (!take(',')) return fail("Expected comma or closing bracket");
        }
    }
    if (!take('}')) return fail("Expected end of object");
    space();
    if (i != body.size()) return fail("Unexpected trailing data");
    return in;
}
inline std::string validate(const Input& in) {
    if(!in.error.empty()) return in.error;
    if(in.data.empty()) return "Empty sample";
    if(in.data.size()>MAX_SIZE) return "Too many observations";
    for(double x:in.data) if(!std::isfinite(x)) return "Non-finite number";
    return "";
}
inline Output calculate(const Input& in) {
    const auto error = validate(in);
    if (!error.empty()) throw std::invalid_argument(error);
    Output out;
    out.sample_size = in.data.size();
    std::map<double, size_t> counts;
    for (double x : in.data) ++counts[x == 0 ? 0 : x];
    for (auto p : counts)
        if (p.second > out.max_frequency) out.max_frequency = p.second;
    if (out.max_frequency > 1) {
        for (auto p : counts)
            if (p.second == out.max_frequency) out.modes.push_back(p.first);
    }
    size_t k = out.modes.size();
    if (k == 0) out.distribution_type = "no_mode";
    else if (k == 1) out.distribution_type = "unimodal";
    else if (k == 2) out.distribution_type = "bimodal";
    else out.distribution_type = "multimodal";
    return out;
}
inline std::string to_json(const Output& out) {
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s << std::setprecision(17);
    s << "{\"sample_size\":" << out.sample_size
      << ",\"max_frequency\":" << out.max_frequency
      << ",\"mode_count\":" << out.modes.size() << ",\"modes\":[";
    for (size_t i = 0; i < out.modes.size(); ++i) {
        if (i) s << ',';
        s << out.modes[i];
    }
    s << "],\"distribution_type\":\"" << out.distribution_type << "\"}";
    return s.str();
}
}
