#pragma once
#include "variant_mine.hpp"
#include <utility>
namespace TaskVariant {
inline std::vector<std::pair<std::string, bool>> run_tests() {
    std::vector<std::pair<std::string, bool>> tests;
    auto check = [&](std::string name, std::string json,
                     std::vector<double> modes, size_t f, bool valid = true) {
        auto in = parse(json);
        bool ok = validate(in).empty() == valid;
        if (ok && valid) {
            auto out = calculate(in);
            size_t k = modes.size();
            std::string type = k == 0 ? "no_mode" : k == 1 ? "unimodal" :
                               k == 2 ? "bimodal" : "multimodal";
            ok = out.modes == modes && out.max_frequency == f &&
                 out.sample_size == in.data.size() && out.distribution_type == type;
        }
        tests.emplace_back(name, ok);
    };
    check("Single mode", R"({"data":[1,2,2,3]})", {2}, 2);
    check("Two modes", R"({"data":[1,1,2,2,3]})", {1,2}, 2);
    check("Three modes", R"({"data":[1,1,2,2,3,3]})", {1,2,3}, 2);
    check("Distinct values", R"({"data":[1,2,3]})", {}, 1);
    check("Constant sample", R"({"data":[5,5,5]})", {5}, 3);
    check("Negative values", R"({"data":[-2,-2,0]})", {-2}, 2);
    check("Fractions", R"({"data":[1.5,1.5,2.7]})", {1.5}, 2);
    check("Signed zero", R"({"data":[0,-0,1]})", {0}, 2);
    check("One element", R"({"data":[7]})", {}, 1);
    check("Sorted output", R"({"data":[2,1,2,1]})", {1,2}, 2);
    check("Exponent", R"({"data":[1e1,10,2]})", {10}, 2);
    check("Empty array", R"({"data":[]})", {}, 0, false);
    check("Missing field", "{}", {}, 0, false);
    check("Null field", R"({"data":null})", {}, 0, false);
    check("Boolean element", R"({"data":[true]})", {}, 0, false);
    check("Trailing comma", R"({"data":[1,]})", {}, 0, false);
    check("Leading zero", R"({"data":[01]})", {}, 0, false);
    check("Overflow", R"({"data":[1e999]})", {}, 0, false);
    check("String element", R"({"data":["2"]})", {}, 0, false);
    std::string large = R"({"data":[0)";
    for (size_t i = 0; i < MAX_SIZE; ++i) large += ",0";
    large += "]}";
    check("Above maximum length", large, {}, 0, false);
    return tests;
}
}
