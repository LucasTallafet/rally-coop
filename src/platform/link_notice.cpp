#include "platform/link_notice.h"

#include <cstdio>

namespace rally::platform {

LinkNoticeState LinkNotice::update(double now_s, bool valid, double sigma_s, double loss) {
    LinkNoticeState out;
    out.variation = valid && sigma_s > kLinkSigmaLimitS;
    out.loss = valid && loss > kLinkLossLimit;
    const bool bad = out.variation || out.loss;
    if (bad) {
        if (!bad_) {
            bad_since_ = now_s;
        }
        if (now_s - bad_since_ >= kLinkHoldS) {
            shown_ = true;
        }
    } else {
        if (bad_ || !valid) {
            good_since_ = now_s;
        }
        if (shown_ && now_s - good_since_ >= kLinkClearS) {
            shown_ = false;
        }
    }
    // good_since_ arranca en 0: sin condición desde el principio no hay nada que quitar.
    bad_ = bad;
    out.show = shown_;
    return out;
}

std::string link_notice_short() { return "red inestable"; }

std::string link_notice_text(double sigma_s, double loss) {
    char buffer[96];
    std::snprintf(buffer, sizeof buffer, "red inestable: variación %.0f ms, pérdida %.0f %%",
                  sigma_s * 1000.0, loss * 100.0);
    return buffer;
}

} // namespace rally::platform
