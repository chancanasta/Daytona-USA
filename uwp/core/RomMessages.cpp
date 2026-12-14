#include "core/RomMessages.h"

namespace dusa {

std::vector<std::string> romErrorLines(const ImportResult& r) {
    switch (r.outcome) {
        case ImportOutcome::Ok: return {};
        case ImportOutcome::NoUsb: return {"Insert a USB drive with daytona.zip in its top folder."};
        case ImportOutcome::NotFound: return {"daytona.zip wasn't found in the top folder of the USB drive."};
        case ImportOutcome::Invalid: break;
    }
    if (r.report.status == RomStatus::CopyFailed) return {"daytona.zip couldn't be copied. Check the USB drive and try again."};
    constexpr size_t kMax = 6;
    std::vector<std::string> out{"This daytona.zip can't be used:"};
    const auto& p = r.report.problems;
    for (size_t i = 0; i < p.size() && i < kMax; ++i) out.push_back(p[i]);
    if (p.size() > kMax) out.push_back("+" + std::to_string(p.size() - kMax) + " more");
    return out;
}

} // namespace dusa
