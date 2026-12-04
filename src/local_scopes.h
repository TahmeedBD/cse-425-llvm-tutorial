#ifndef TOY_LOCAL_SCOPES_H
#define TOY_LOCAL_SCOPES_H

#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace toy {

template <typename Binding> class LocalScopes {
public:
  void reset() {
    scopes_.clear();
    push();
  }

  void push() { scopes_.emplace_back(); }
  void pop() { scopes_.pop_back(); }

  bool declare(const std::string &name, Binding binding) {
    return scopes_.back().emplace(name, std::move(binding)).second;
  }

  const Binding *find(const std::string &name) const {
    for (auto scope = scopes_.rbegin(); scope != scopes_.rend(); ++scope) {
      const auto binding = scope->find(name);
      if (binding != scope->end())
        return &binding->second;
    }
    return nullptr;
  }

private:
  std::vector<std::unordered_map<std::string, Binding>> scopes_;
};

} // namespace toy

#endif
