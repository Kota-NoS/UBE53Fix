#include "Audit.h"
#include <iostream>
int main(int argc, char **argv) {
    using namespace audit;
    constexpr auto blankPath = R"(meshes\actors\character\character assets\TNG\f_blank.nif)";
    if (!emptyFemaleOverlay(true,true,blankPath) ||
        !emptyFemaleOverlay(true,true,"actors/character/character assets/tng/f_blank.nif") ||
        emptyFemaleOverlay(false,true,blankPath) || emptyFemaleOverlay(true,false,blankPath) ||
        emptyFemaleOverlay(true,true,nullptr) || emptyFemaleOverlay(true,true,"!UBE/sos_addon/ube_penis_male_1.nif"))
        return 91;
    constexpr U left = 1u << 24;
    Row red{1, 101, left, leg, leg, leg, "Red, \"A\"", "orig", "ube", "az\\hawaii\\leg_1.nif"};
    Row pink{2, 102, leg, leg, leg, leg, "Pink", "orig", "ube", red.file};
    Row blue{3, 103, leg, left, leg, leg, "Blue", "orig", "ube", red.file};
    Pair ok{{leg, "ok"}, {leg, "ok"}, true};
    if (flags(red, ok, true).size() != 4 || flags(pink, ok, true).size() != 2 ||
        flags(blue, ok, true).size() != 3)
        return 1;
    if (normalize("Meshes/!UBE/A.NIF") != "!ube\\a.nif" || safeFile("..\\a.nif") || safeFile("C:\\foo.nif") ||
        safeFile("\\a.nif"))
        return 2;
    Pair missing{{0, "未検出"}, {leg, "ok"}, true};
    if (flags(pink, missing, false) != std::vector<std::string>{"NIF未検出"})
        return 3;
    Pair unequal{{body, "ok"}, {leg, "ok"}, true};
    if (flags(pink, unequal, false) != std::vector<std::string>{"体重差分不一致"})
        return 4;
    if (cell("=1") != "\"'=1\"" || cell("a\"b") != "\"a\"\"b\"" || numbers(leg | left) != "53 54")
        return 5;
    Row top{4, 104, body, body | leg, body, body, "Top", "orig", "ube", "test.nif"};
    auto issues = flags(top, Pair{{}, {body, "ok"}, false}, false);
    if (std::find(issues.begin(), issues.end(), "ARMAの53未使用候補") == issues.end())
        return 6;
    if (argc == 3) {
        if (probe(std::string(argv[1]) + red.file).bits != leg)
            return 7;
        write(argv[2], {red, pink, blue, top}, argv[1]);
    }
    return 0;
}
