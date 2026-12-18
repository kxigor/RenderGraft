#pragma once

namespace rgf::ui {

struct MenuFooter {
  const char* button{};
  const char* hint{};
};

void SetNextMenuLayout() noexcept;
[[nodiscard]] bool DrawMenuFooter(const MenuFooter& footer) noexcept;

}  // namespace rgf::ui
