#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ListView;
struct ObjectEventData;
}

namespace nolimits {
struct SavePackageAdditionalFilesDialog : engine::gui::Dialog {
    explicit SavePackageAdditionalFilesDialog(engine::FilePath const& base);
    ~SavePackageAdditionalFilesDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::vector<engine::FilePath> detected_files;
    std::vector<engine::FilePath> chosen_files;
    engine::FilePath base_path;

    void update_remove_button();

private:
    void fill_list(engine::gui::ListView* list, std::vector<engine::FilePath> const& files, std::string& item_text) const;
    static bool contains_path(std::vector<engine::FilePath> const& files, engine::FilePath const& path);
};

}
