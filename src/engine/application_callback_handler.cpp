#include "engine/application_callback_handler.hpp"

#include <cstdint>
#include <new>

namespace engine {

void ApplicationCallbackHandler::update() {
}

void ApplicationCallbackHandler::render(RendererContext*) {
}

void ApplicationCallbackHandler::finish_frame() {
}

void ApplicationCallbackHandler::on_key(KeyCode, std::int32_t, KeyAction) {
}

void ApplicationCallbackHandler::on_character(std::uint32_t) {
}

void ApplicationCallbackHandler::on_resize(std::int32_t, std::int32_t, std::int32_t) {
}

void ApplicationCallbackHandler::on_mouse_click(MouseButton, gui::ButtonAction, gui::Point const*) {
}

void ApplicationCallbackHandler::on_mouse_move(gui::Point const*) {
}

void ApplicationCallbackHandler::on_relative_mouse_move(gui::Point const*) {
}

void ApplicationCallbackHandler::on_mouse_wheel(gui::WheelMotion const*, gui::Point const*) {
}

void ApplicationCallbackHandler::on_renderer_ready() {
}

void ApplicationCallbackHandler::on_renderer_pre_destroy() {
}

bool ApplicationCallbackHandler::on_message(RendererMessage message, void*) {
    return message == RendererMessage::close_request;
}

void ApplicationCallbackHandler::on_gesture(std::int32_t, gui::GestureMotion const*) {
}

void ApplicationCallbackHandler::on_activated() {
}

void ApplicationCallbackHandler::prepare_render_view(RendererContext*, ViewState*, MainView const*) const {
}

void ApplicationCallbackHandler::start_occlusion_views(RendererContext*, ViewState*, MainView const*, bool) {
}

void ApplicationCallbackHandler::finish_occlusion_views() {
}

std::int64_t ApplicationCallbackHandler::filter_message(std::int64_t message) const {
    return message;
}

void ApplicationCallbackHandler::on_scene_event(RendererContext*, ViewState const*) {
}

void ApplicationCallbackHandler::render_eye_view(RendererContext*, ViewState*, StereoViewSetup const*, MainView*, LightRenderLists*, bool, bool) {
}

}
