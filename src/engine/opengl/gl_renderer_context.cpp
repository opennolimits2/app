#include "engine/opengl/gl_renderer_context.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_conversion.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/gl_dynamic_draw.hpp"
#include "engine/opengl/gl_frame_buffer.hpp"
#include "engine/opengl/gl_shared_sampler.hpp"
#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/gl_texture.hpp"
#include "engine/opengl/instance_stream_binding.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/opengl/opengl_stream_buffer.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_queue.hpp"
#include "engine/render_queue_instance_iterator.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader.hpp"
#include "engine/texture.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <variant>
#include <vector>

namespace engine::opengl {
namespace {
constexpr std::uint8_t not_instanced_flag = 0x80;

constexpr std::uint32_t COLOR_MASK_CHANNELS = 0xf;

constexpr std::uint64_t INSTANCES_PER_BATCH = 0x2aa;

void enable_blending(RenderStateFlag& wanted) {
    auto& flags = render_state_flags;
    if (!has_flag(flags, RenderStateFlag::blending)) {
        flags |= RenderStateFlag::blending;
        glEnable(GL_BLEND);
    }
    wanted |= RenderStateFlag::blending;
}

void set_blend_function(GLenum source, GLenum destination) {
    auto& cache = blend_function_cache();
    if (cache.source == source && cache.destination == destination) {
        return;
    }
    cache = {.source = source, .destination = destination};
    glBlendFunc(source, destination);
}

void apply_stencil(StencilCommand const& command, RenderStateFlag& wanted) {
    auto& flags = render_state_flags;
    if (!has_flag(flags, RenderStateFlag::stencil_test)) {
        flags |= RenderStateFlag::stencil_test;
        glEnable(GL_STENCIL_TEST);
    }
    auto const function = command.function;
    auto const reference = command.reference;
    auto const mask = command.mask;
    auto const fail = command.fail;
    auto const depth_fail = command.depth_fail;
    auto const depth_pass = command.depth_pass;
    auto& stencil = stencil_state();
    if (function != stencil.function || reference != stencil_reference() || mask != stencil.value_mask) {
        stencil_reference() = reference;
        stencil.function = function;
        stencil.value_mask = mask;
        glStencilFunc(function, reference, static_cast<GLuint>(mask));
    }
    wanted |= RenderStateFlag::stencil_test;
    if (fail == stencil.fail && depth_fail == stencil.depth_fail && depth_pass == stencil.depth_pass) {
        return;
    }
    stencil.fail = fail;
    stencil.depth_fail = depth_fail;
    stencil.depth_pass = depth_pass;
    glStencilOp(fail, depth_fail, depth_pass);
}

void collect_uniform_arrays(DrawCommand const& draw) {
    auto& arrays = pending_uniform_arrays();
    for (auto& array : arrays) {
        array.location = -1;
        array.count = 0;
        array.pending = false;
    }
    for (auto const& binding : draw.uniform_arrays) {
        auto const location = binding.location;
        auto const count = binding.linked_vector_count;
        if (count < 1) {
            continue;
        }
        auto& array = arrays[binding.array];
        array.pending = true;
        ASSERT(location != -1);
        if (array.location == -1) {
            array.location = location;
            array.count = count;
        } else {
            ASSERT(array.location == location);
            array.count = array.count > count ? array.count : count;
        }
    }
}

void apply_material(GLRendererContext const* context, ShaderSetupPass const* pass, RenderQueue const* queue, GameObject const* object) {
    auto const& queue_commands = pass->commands.queue_commands;
    if (queue_commands.empty()) {
        return;
    }
    apply_material_parameters(context, queue, queue_commands, object);
}
}

std::uint64_t GLRendererContext::draw_static_queues(Shader const* shader, ShaderSetupPass const* pass) const {
    auto const* queue = shader->first_static_queue;
    if (queue == nullptr) {
        return 0;
    }
    apply_object_uniforms(pass->commands.draw, nullptr);
    if (instanced_drawing) {
        log_at_level(LogLevel::notice)("static instanced\n");
    }
    std::uint64_t drawn = 0;
    for (; queue != nullptr; queue = queue->next_within_state) {
        apply_material(this, pass, queue, nullptr);
        drawn = draw_render_queue(queue, pass->bind_setup) + drawn;
    }
    return drawn;
}

std::uint64_t GLRendererContext::draw_dynamic_objects(ShaderSetupPass const* pass, RenderQueue const* queue) const {
    std::uint64_t drawn = 0;
    MatrixState::current() = &MatrixState::object();
    for (; queue != nullptr; queue = queue->next_within_state) {
        for (auto const& block : queue->entity_blocks) {
            for (std::uint64_t index = 0; index < block->count; ++index) {
                auto const* object = block->entities[index];
                MatrixState::object().valid_bits = {};
                MatrixState::object().camera_relative = has_flag(object->flags, GameObjectFlag::uniform_scale);
                convert_to_matrix4x4<float, float>(object->world, MatrixState::object().model);
                apply_object_uniforms(pass->commands.draw, object);
                apply_material(this, pass, queue, object);
                drawn = draw_render_queue(queue, pass->bind_setup) + drawn;
            }
        }
    }
    MatrixState::current() = &SceneMatrixState::instance().matrices;
    return drawn;
}

std::uint64_t GLRendererContext::draw_instanced_objects(Shader const* shader, ShaderSetupPass const* pass, RenderQueue const* queue) const {
    std::uint64_t drawn = 0;
    for (; queue != nullptr; queue = queue->next_within_state) {
        auto remaining = queue->entity_count;
        if (remaining == 0) {
            continue;
        }
        auto const& blocks = queue->entity_blocks;
        auto const* first = blocks.front()->entities[0];
        apply_object_uniforms(pass->commands.draw, first);
        apply_material(this, pass, queue, first);
        RenderQueueInstanceIterator iterator(*queue);
        auto previous = remaining;
        do {
            auto const count = remaining < INSTANCES_PER_BATCH ? remaining : INSTANCES_PER_BATCH;
            auto const bytes = count * 0x60;
            std::uint64_t mapped_size = 0;
            std::uint64_t offset = 0;
            auto* const data = instance_stream_buffer->map(bytes, bytes, &mapped_size, &offset);
            auto& binding = InstanceStreamBinding::instance();
            binding.buffer = static_cast<GLStreamBufferWithSingleBuffer<StreamBufferMode::vertex>*>(instance_stream_buffer.get())->buffer_name;
            binding.offset = static_cast<std::uint32_t>(offset);
            ASSERT(mapped_size >= bytes);
            iterator.fill_instance_attributes(shader->setup.flags, data, count);
            instance_stream_buffer->commit(bytes);
            binding.instances = static_cast<std::int32_t>(count);
            drawn = draw_render_queue(queue, pass->bind_setup) + drawn;
            previous = remaining;
            remaining = remaining - count;
        } while (previous > INSTANCES_PER_BATCH);
    }
    return drawn;
}

namespace {
struct PassCommandApplier {
    RenderStateFlag& wanted;

    void operator()(DisableDepthWritesCommand const&) const {
        wanted |= RenderStateFlag::depth_writes_disabled;
        auto& flags = render_state_flags;
        if (!has_flag(flags, RenderStateFlag::depth_writes_disabled)) {
            flags |= RenderStateFlag::depth_writes_disabled;
            glDepthMask(0);
        }
    }

    void operator()(StencilCommand const& command) const {
        apply_stencil(command, wanted);
    }

    void operator()(PolygonOffsetCommand const&) const {
        if (frame_buffer_usage(render_target_attachment_bits) == FrameBufferUsage::shadow_map) {
            return;
        }
        wanted |= RenderStateFlag::polygon_offset;
        auto& flags = render_state_flags;
        if (has_flag(flags, RenderStateFlag::polygon_offset)) {
            return;
        }
        flags |= RenderStateFlag::polygon_offset;
        glPolygonOffset(-1.0f, -2.0f);
        glEnable(GL_POLYGON_OFFSET_FILL);
    }

    void operator()(DisableCullingCommand const&) const {
        wanted |= RenderStateFlag::culling_disabled;
        auto& flags = render_state_flags;
        if (has_flag(flags, RenderStateFlag::culling_disabled)) {
            return;
        }
        flags |= RenderStateFlag::culling_disabled;
        glDisable(GL_CULL_FACE);
    }

    void operator()(LightCommand const& command) const {
        apply_light_command(command);
    }

    void operator()(SunLightCommand const& command) const {
        apply_sun_light_command(command);
    }

    void operator()(SamplerCommand const& command) const {
        auto& binding = texture_units()[command.unit];
        if (binding.sampler == command.sampler_name) {
            return;
        }
        binding.sampler = command.sampler_name;
        glBindSampler(command.unit, command.sampler_name);
    }

    void operator()(TextureCommand const& command) const {
        static_cast<GLTexture const*>(command.texture)->bind_to_unit(static_cast<std::int32_t>(command.unit), command.with_sampler);
    }

    void operator()(TextureSlotCommand const& command) const {
        auto const slot = command.slot;
        if (slot >= GLOBAL_TEXTURE_COUNT) {
            return;
        }
        auto const& texture = RendererLightState::instance().global_textures[slot];
        if (texture == nullptr) {
            return;
        }
        static_cast<GLTexture const*>(texture.get())->bind_to_unit(static_cast<std::int32_t>(command.unit), command.with_sampler);
    }

    void operator()(BlendFunctionCommand const& command) const {
        enable_blending(wanted);
        set_blend_function(command.source, command.destination);
    }

    void operator()(AlphaBlendCommand const&) const {
        enable_blending(wanted);
        set_blend_function(0x302, 0x303);
    }

    void operator()(AdditiveBlendCommand const&) const {
        enable_blending(wanted);
        set_blend_function(GL_ONE, GL_ONE);
    }

    void operator()(MultiplicativeBlendCommand const&) const {
        enable_blending(wanted);
        set_blend_function(0x306, GL_ZERO);
    }

    void operator()(AdditiveAlphaBlendCommand const&) const {
        enable_blending(wanted);
        set_blend_function(0x302, GL_ONE);
    }

    void operator()(PremultipliedBlendCommand const&) const {
        enable_blending(wanted);
        set_blend_function(GL_ONE, 0x303);
    }

    void operator()(AlphaToCoverageCommand const&) const {
        wanted |= RenderStateFlag::alpha_to_coverage;
        auto& flags = render_state_flags;
        if (has_flag(flags, RenderStateFlag::alpha_to_coverage)) {
            return;
        }
        flags |= RenderStateFlag::alpha_to_coverage;
        glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    }
};
}

std::uint64_t GLRendererContext::render(Shader const* shader, ShaderSetupPass const* pass) const {
    RenderStateFlag wanted{};
    instanced_drawing = (pass->bind_setup->instance_attributes[0] & not_instanced_flag) == 0;
    auto const& commands = pass->commands;
    PassCommandApplier const applier{.wanted = wanted};
    for (auto const& command : commands.pass_commands) {
        std::visit(applier, command);
    }
    auto const& draw = commands.draw;
    auto const depth_function = draw.depth_function;
    auto& depth_cache = depth_function_cache();
    if (depth_cache != depth_function) {
        depth_cache = depth_function;
        glDepthFunc(depth_function);
    }
    auto& mask_cache = color_mask_cache;
    auto const mask_bits = draw.color_mask_bits;
    auto const attachment_count = draw.color_attachment_count;
    if (mask_bits != static_cast<std::uint32_t>(mask_cache) && attachment_count >= 1) {
        std::uint32_t mask = COLOR_MASK_CHANNELS;
        std::uint32_t index = 0;
        do {
            auto const current = static_cast<std::uint32_t>(mask_cache);
            auto const wanted_channels = mask & mask_bits;
            if ((current & mask) != wanted_channels) {
                mask_cache = static_cast<std::int32_t>((current & ~mask) | wanted_channels);
                auto const channels = wanted_channels >> (index * 4);
                glColorMaski(index, channels & 1, (channels >> 1) & 1, (channels >> 2) & 1, (channels >> 3) & 1);
            }
            mask <<= 4;
            ++index;
        } while (static_cast<std::uint32_t>(attachment_count) != index);
    }
    if (current_program != draw.program_name) {
        ++program_switch_count;
        current_program = draw.program_name;
        glUseProgram(draw.program_name);
    }
    collect_uniform_arrays(draw);
    apply_state_uniform_group(draw);
    write_uniform_array_entries(draw.pass_uniforms, nullptr);
    upload_uniform_entries(draw.pass_uniforms, nullptr);
    auto const changed = render_state_flags ^ wanted;
    if (changed != RenderStateFlag{}) {
        ++render_state_reset_count;
        if (has_flag(changed, RenderStateFlag::depth_writes_disabled)) {
            glDepthMask(1);
        }
        if (has_flag(changed, RenderStateFlag::culling_disabled)) {
            glEnable(GL_CULL_FACE);
        }
        if (has_flag(changed, RenderStateFlag::stencil_test)) {
            glDisable(GL_STENCIL_TEST);
        }
        if (has_flag(changed, RenderStateFlag::alpha_to_coverage)) {
            glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
        }
        if (has_flag(changed, RenderStateFlag::blending)) {
            glDisable(GL_BLEND);
        }
        if (has_flag(changed, RenderStateFlag::polygon_offset)) {
            glDisable(GL_POLYGON_OFFSET_FILL);
        }
        render_state_flags = render_state_flags ^ changed;
    }
    auto drawn = draw_static_queues(shader, pass);
    if (auto const* moveable_queues = shader->first_moveable_queue; moveable_queues != nullptr) {
        if (instanced_drawing) {
            drawn = draw_instanced_objects(shader, pass, moveable_queues) + drawn;
        } else {
            drawn = draw_dynamic_objects(pass, moveable_queues) + drawn;
        }
    }
    auto* const current_dynamic_draw = static_cast<GLDynamicDraw*>(dynamic_draw);
    if (current_dynamic_draw == nullptr) {
        return drawn;
    }
    if (instanced_drawing) {
        log_at_level(LogLevel::notice)("dynamic draw instanced\n");
    }
    apply_object_uniforms(draw, nullptr);
    upload_pending_uniform_arrays();
    return current_dynamic_draw->draw(this, *pass->bind_setup) + drawn;
}

void GLRendererContext::bind_back_buffer() {
    auto const size = back_buffer_size();
    ViewportRectangle const rectangle = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    RenderTargetClear const clear_buffers{};
    set_render_target(nullptr, &rectangle, &clear_buffers);
}

bool GLRendererContext::get_boolean(RendererContextBoolean type) const {
    log_at_level(LogLevel::warning)("GLRendererContext::getBoolean(%d) not implemented yet\n", static_cast<std::uint32_t>(type));
    return false;
}

void GLRendererContext::set_boolean(RendererContextBoolean type, bool) const {
    log_at_level(LogLevel::warning)("GLRendererContext::setBoolean(%d) not implemented yet\n", static_cast<std::uint32_t>(type));
}

void GLRendererContext::set_depth_range(float near, float far) const {
    glDepthRange(static_cast<GLdouble>(near), static_cast<GLdouble>(far));
}

void GLRendererContext::set_culling(bool enabled) const {
    auto& flags = render_state_flags;
    auto const current = flags;
    if (enabled) {
        if (!has_flag(current, RenderStateFlag::culling_disabled)) {
            return;
        }
        flags = current & ~RenderStateFlag::culling_disabled;
        glEnable(GL_CULL_FACE);
        return;
    }
    if (has_flag(current, RenderStateFlag::culling_disabled)) {
        return;
    }
    flags = current | RenderStateFlag::culling_disabled;
    glDisable(GL_CULL_FACE);
}

void GLRendererContext::set_front_face_clockwise(bool clockwise_front) const {
    auto& cache = front_face_clockwise();
    if (cache == clockwise_front) {
        return;
    }
    cache = clockwise_front;
    glFrontFace(clockwise_front ? GL_CW : GL_CCW);
}

void GLRendererContext::set_polygon_offset(bool enabled, float factor, float units) const {
    auto& flags = render_state_flags;
    flags = flags & ~RenderStateFlag::polygon_offset;
    if (enabled) {
        glPolygonOffset(factor, units);
        glEnable(GL_POLYGON_OFFSET_FILL);
        return;
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
}

void GLRendererContext::clear(ClearBuffer const* buffers, std::uint32_t color, std::int32_t stencil) {
    GLbitfield mask = 0;
    auto bits = *buffers;
    if (has_flag(bits, ClearBuffer::depth)) {
        auto& flags = render_state_flags;
        auto const current = flags;
        if (has_flag(current, RenderStateFlag::depth_writes_disabled)) {
            flags = current ^ RenderStateFlag::depth_writes_disabled;
            glDepthMask(1);
            bits = *buffers;
        }
        mask = GL_DEPTH_BUFFER_BIT;
    }
    if (has_flag(bits, ClearBuffer::color)) {
        mask |= GL_COLOR_BUFFER_BIT;
        if (clear_color != color) {
            clear_color = color;
            auto const& unit = BitmapConversion::srgb_to_linear_table();
            auto const alpha = static_cast<float>(color >> 24) / 255.0f;
            glClearColor(unit[color & 0xff], unit[(color >> 8) & 0xff], unit[(color >> 16) & 0xff], alpha);
        }
        auto& color_mask = color_mask_cache;
        if (color_mask != -1) {
            color_mask = -1;
            glColorMask(1, 1, 1, 1);
        }
    }
    if (has_flag(*buffers, ClearBuffer::stencil)) {
        mask |= GL_STENCIL_BUFFER_BIT;
        if (clear_stencil != stencil) {
            clear_stencil = stencil;
            glClearStencil(stencil);
        }
        glClear(mask);
        return;
    }
    if (mask != 0) {
        glClear(mask);
    }
}

void GLRendererContext::set_viewport(ViewportRectangle const* rectangle) const {
    auto& cache = viewport_cache();
    if (rectangle->x == cache.x && rectangle->y == cache.y && rectangle->width == cache.width && rectangle->height == cache.height) {
        return;
    }
    BackBufferSize size;
    if (!validate_viewport(rectangle, &size)) {
        return;
    }
    cache = *rectangle;
    glViewport(rectangle->x, rectangle->y, rectangle->width, rectangle->height);
    store_viewport_state(&size, rectangle);
}

void GLRendererContext::set_render_target(FrameBuffer* render_target, ViewportRectangle const* rectangle, RenderTargetClear const* clear_buffers) {
    auto* const target = static_cast<GLFrameBuffer*>(render_target);
    auto const name = target != nullptr ? target->framebuffer_name : GLuint{0};
    auto const& cache = viewport_cache();
    auto const unchanged = current_render_target() == target && name == bound_framebuffer && rectangle->x == cache.x &&
                           rectangle->y == cache.y && rectangle->width == cache.width && rectangle->height == cache.height;
    if (!unchanged) {
        auto& bits = render_target_attachment_bits;
        if (target != nullptr) {
            unbind_render_target_textures(target);
            current_render_target() = target;
            bits = with_frame_buffer_usage(bits, static_cast<FrameBufferUsage>(target->attachment_bits));
        } else {
            current_render_target() = nullptr;
            bits = with_frame_buffer_usage(bits, FrameBufferUsage::none);
        }
        if (bound_framebuffer != name) {
            ++framebuffer_bind_count;
            bound_framebuffer = name;
            bind_framebuffer(GL_FRAMEBUFFER, name);
        }
        set_viewport(rectangle);
        auto const* current =
            get_render_target();
        auto size = render_target_size(current);
        store_viewport_state(&size, rectangle);
    }
    if (target == nullptr) {
        return;
    }
    auto const requested = *clear_buffers;
    if (requested == RenderTargetClear{}) {
        return;
    }
    auto buffers = ClearBuffer{};
    if (has_flag(requested, RenderTargetClear::color)) {
        auto const has_color = target->textures[0] != nullptr;
        if (has_flag(requested, RenderTargetClear::depth_stencil)) {
            buffers = with_flag(ClearBuffer::depth | ClearBuffer::stencil, ClearBuffer::color, has_color);
        } else {
            if (!has_color) {
                return;
            }
            buffers = ClearBuffer::color;
        }
    } else {
        buffers = ClearBuffer::depth | ClearBuffer::stencil;
    }
    clear(&buffers, 0, 0);
}

void GLRendererContext::release_render_target(GLFrameBuffer const* target) {
    if (target == nullptr) {
        return;
    }
    if (current_render_target() != target && target->framebuffer_name != bound_framebuffer) {
        return;
    }
    auto const size = back_buffer_size();
    ViewportRectangle const rectangle = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    RenderTargetClear const clear_buffers{};
    set_render_target(nullptr, &rectangle, &clear_buffers);
}

GLFrameBuffer* GLRendererContext::get_render_target() const {
    return current_render_target();
}

void GLRendererContext::flush_commands() {
    glFlush();
}

void GLRendererContext::insert_marker(char const*) const {}

void GLRendererContext::blit(FrameBuffer* source, FrameBuffer* target, std::array<std::int32_t, 2> const* position,
                             std::array<std::int32_t, 2> const* size, std::array<std::int32_t, 2> const* destination) {
    OpenGLRenderer::instance()->blit_frame_buffer(this, static_cast<GLFrameBuffer*>(source), static_cast<GLFrameBuffer*>(target), (*position)[0], (*position)[1], (*size)[0], (*size)[1], destination, false);
}

void GLRendererContext::copy_frame_buffer_to_texture(FrameBuffer const* source_frame_buffer, ViewportRectangle const* rectangle, std::int32_t x_offset,
                                                     std::int32_t y_offset, Texture const* target_texture, std::int32_t level,
                                                     std::uint32_t cube_face) const {
    auto const* const source = static_cast<GLFrameBuffer const*>(source_frame_buffer);
    auto const* const texture = static_cast<GLTexture const*>(target_texture);
    constexpr std::array<GLenum, 6> CUBE_FACE_TARGETS = {0x8515, 0x8516, 0x8517, 0x8518, 0x8519, 0x851a};
    Texture const& base = *texture;
    if (!has_flag(base.flags, TextureFlag::render_target)) {
        log_error("OGL: copyFrameBufferToTexture: tex is not rendertarget\n");
        return;
    }
    if (rectangle->x < 0 || rectangle->y < 0 || rectangle->width < 0 || (y_offset | x_offset | rectangle->height) < 0) {
        log_error("Internal error: invalid copy rect parameters: %d %d %d %d %d %d\n", rectangle->x, rectangle->y, rectangle->width, rectangle->height,
                  x_offset, y_offset);
        return;
    }
    if (rectangle->width == 0 || rectangle->height < 1) {
        return;
    }
    GLuint previous_name;
    std::int32_t source_width;
    std::int32_t source_height;
    if (source != nullptr) {
        previous_name = source->framebuffer_name;
        if (previous_name != bound_framebuffer) {
            bind_framebuffer(GL_FRAMEBUFFER, previous_name);
        }
        read_buffer(0x8ce0);
        source_width = source->width;
        source_height = source->height;
    } else {
        previous_name = bound_framebuffer;
        read_buffer(GL_BACK);
        source_width = back_buffer_size().width;
        source_height = back_buffer_size().height;
    }
    if (rectangle->x + rectangle->width > source_width || rectangle->y + rectangle->height > source_height) {
        log_error("Internal error: invalid source rect\n");
    } else if (rectangle->width + x_offset > base.size.width || rectangle->height + y_offset > base.size.height) {
        log_error("Internal error: source rect does not match with texture size\n");
    } else {
        GLenum bind_target = GL_TEXTURE_2D;
        GLenum copy_target = GL_TEXTURE_2D;
        if (has_flag(base.flags, TextureFlag::cube_map)) {
            if (cube_face >= CUBE_FACE_TARGETS.size()) {
                log_error("Internal error: invalid cube side index\n");
                cube_face = 0;
            }
            copy_target = CUBE_FACE_TARGETS[cube_face];
            bind_target = GL_TEXTURE_CUBE_MAP;
        }
        unbind_texture_unit(0);
        if (active_texture_unit() != 0) {
            active_texture_unit() = 0;
            glActiveTexture(GL_TEXTURE0);
        }
        glBindTexture(bind_target, texture->active_texture_name);
        copy_tex_sub_image_2d(copy_target, level, x_offset, y_offset, rectangle->x, rectangle->y, rectangle->width, rectangle->height);
        glBindTexture(bind_target, 0);
    }
    if (previous_name != bound_framebuffer) {
        bind_framebuffer(GL_FRAMEBUFFER, bound_framebuffer);
    }
}

void GLRendererContext::set_texture_filtering(std::int32_t level) const {
    constexpr GLenum TEXTURE_MAX_ANISOTROPY = 0x84fe;
    std::int32_t maximum = 1;
    OpenGLRenderer::instance()->get_integer(RendererInteger::maximum_anisotropy, &maximum);
    auto const limited = maximum < level ? maximum : level;
    auto const wanted = static_cast<TextureFilter>(limited);
    for (auto const& weak : shared_samplers()) {
        auto const sampler = weak.lock();
        if (sampler == nullptr) {
            continue;
        }
        auto const name = sampler->sampler_name;
        if (name == 0 || sampler->global_filtering != 1 || sampler->filter_level == wanted) {
            continue;
        }
        unbind_sampler(nullptr, name);
        if (wanted == TextureFilter::trilinear) {
            glSamplerParameteri(name, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glSamplerParameteri(name, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glSamplerParameteri(name, TEXTURE_MAX_ANISOTROPY, 1);
        } else if (wanted == TextureFilter::bilinear) {
            glSamplerParameteri(name, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
            glSamplerParameteri(name, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glSamplerParameteri(name, TEXTURE_MAX_ANISOTROPY, 1);
        } else if (wanted < TextureFilter::anisotropic) {
            continue;
        } else {
            glSamplerParameteri(name, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glSamplerParameteri(name, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glSamplerParameteri(name, TEXTURE_MAX_ANISOTROPY, static_cast<GLint>(wanted));
        }
        sampler->filter_level = wanted;
    }
}
}
