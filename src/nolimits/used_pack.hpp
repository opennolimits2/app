#pragma once

#include <string>
#include <vector>

namespace engine {
struct XMLTagElement;
}

namespace nolimits {
struct PackageAlias;
struct PackageLink;

struct UsedPack {
    std::string identifier;
    std::string name;
    std::string install_hint;

    bool accepts(engine::XMLTagElement const& package_element, std::string const& root_text);
    void parse_links(engine::XMLTagElement const& package_element, std::string const& root_text, std::string& downloadable_content_text,
                     std::vector<PackageAlias>& aliases, std::vector<PackageLink>& links) const;

private:
    bool accepts_locator(std::string const& root_text);
};
}
