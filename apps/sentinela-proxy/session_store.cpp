#include "session_store.hpp"

namespace sentinela::proxy {

std::shared_ptr<Session> SessionStore::acquire(const std::string& id) {
    if (id.empty()) return std::make_shared<Session>();
    const std::lock_guard lock(mutex_);
    auto& session = sessions_[id];
    if (session) return session;
    session = std::make_shared<Session>();
    creation_order_.push_back(id);
    if (creation_order_.size() > max_sessions_) {
        sessions_.erase(creation_order_.front());
        creation_order_.pop_front();
    }
    return sessions_[id];
}

}  // namespace sentinela::proxy
