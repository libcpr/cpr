#include "cpr/callback.h"
#include "cpr/cprtypes.h"
#include <atomic>
#include <functional>
#include <memory>
#include <utility>

namespace cpr {
void CancellationCallback::SetProgressCallback(ProgressCallback& u_cb) {
    user_cb.emplace(std::reference_wrapper{u_cb});
}

void CancellationCallback::SetCancellationState(std::shared_ptr<std::atomic_bool> cs) {
    cancellation_state = std::move(cs);
}

void CancellationCallback::SetRequestCancellationState(std::shared_ptr<std::atomic_bool> cs) {
    request_cancellation_state = std::move(cs);
}

bool CancellationCallback::operator()(cpr_pf_arg_t dltotal, cpr_pf_arg_t dlnow, cpr_pf_arg_t ultotal, cpr_pf_arg_t ulnow) const {
    const bool const_operation = !(cancellation_state && cancellation_state->load()) && !(request_cancellation_state && request_cancellation_state->load());
    return user_cb ? (const_operation && (*user_cb)(dltotal, dlnow, ultotal, ulnow)) : const_operation;
}
} // namespace cpr
