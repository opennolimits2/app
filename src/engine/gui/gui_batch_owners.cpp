#include "engine/gui/gui_image_batch.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_batch_registry.hpp"
#include "engine/gui/gui_batches.hpp"
#include "engine/gui/gui_image_batch_owner.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_text_batch_owner.hpp"
#include "engine/texture.hpp"

#include <algorithm>
#include <vector>

namespace engine::gui {
namespace {

template <typename Batch>
void unregister_batch(Batch* batch, std::vector<Batch*> GuiBatchRegistry::*registry) {
    batch->registered = false;
    auto* batch_registry = gui_batch_registry();
    if (batch_registry == nullptr) {
        return;
    }
    auto& registered = batch_registry->*registry;
    if (auto const position = std::find(registered.begin(), registered.end(), batch); position != registered.end()) {
        registered.erase(position);
    }
}

template <typename Batch>
void register_batch_in(Batch* batch, std::vector<Batch*> GuiBatchRegistry::*registry) {
    batch->registered = true;
    auto* batch_registry = gui_batch_registry();
    if (batch_registry == nullptr) {
        return;
    }
    (batch_registry->*registry).push_back(batch);
}

}

GuiBatchRegistry* gui_batch_registry() {
    return GuiState::instance()->batch_registry.get();
}

void GuiImageBatchOwner::reset() {
    if (batch == nullptr) {
        return;
    }
    if (batch->registered) {
        unregister_batch(batch.get(), &GuiBatchRegistry::image_batches);
    }
    batch.reset();
}

void GuiTextBatchOwner::release() {
    if (batch == nullptr) {
        return;
    }
    if (batch->registered) {
        unregister_batch(batch.get(), &GuiBatchRegistry::text_batches);
    }
    batch.reset();
}

void GuiImageBatchOwner::unregister() {
    if (batch == nullptr || !batch->registered) {
        return;
    }
    unregister_batch(batch.get(), &GuiBatchRegistry::image_batches);
}

void GuiImageBatchOwner::register_batch() {
    if (batch == nullptr || batch->registered) {
        return;
    }
    register_batch_in(batch.get(), &GuiBatchRegistry::image_batches);
}

void GuiTextBatchOwner::unregister() {
    if (batch == nullptr || !batch->registered) {
        return;
    }
    unregister_batch(batch.get(), &GuiBatchRegistry::text_batches);
}

void GuiTextBatchOwner::register_batch() {
    if (batch == nullptr || batch->registered) {
        return;
    }
    register_batch_in(batch.get(), &GuiBatchRegistry::text_batches);
}

}
