#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/hiding_window_pointer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/command.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/edit_view_draw_options.hpp"
#include "nolimits/editor_grid_renderer.hpp"
#include "nolimits/editor_selection_rectangle.hpp"
#include "nolimits/editor_tool_mode.hpp"
#include "nolimits/editor_tool_table.hpp"
#include "nolimits/editor_views.hpp"
#include "nolimits/editor_window_slot_owner.hpp"
#include "nolimits/observed_object.hpp"
#include "nolimits/observer.hpp"
#include "nolimits/path_texture_selection.hpp"
#include "nolimits/perspective_common_view.hpp"
#include "nolimits/pick_move_type.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/terrain.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <vector>

namespace engine {
struct DynamicDraw;
struct File;
struct Frustum;
struct MainView;
struct RenderFrameParameters;
struct RendererContext;
struct Shader;
struct Texture;
struct Entity;
struct XMLTagElement;
}

namespace engine::gui {
struct MenuItem;
struct MenuItemMenu;
struct SplitterView;
struct TextureGlyphFont;
}

namespace nolimits {
enum class EditorModeHint {
    cursor_position = 1u << 0,
    unsnapped_cursor = 1u << 1,
    selection = 1u << 2,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::EditorModeHint> = true;

namespace nolimits {
inline constexpr auto every_mode_hint = EditorModeHint::cursor_position | EditorModeHint::unsnapped_cursor | EditorModeHint::selection;
struct EditObjectGroup;
struct EditorPathList;
struct UsedPack;
struct BitmapCache;
struct NLCoaster;
struct EditObject;
struct Editor;
struct MultiBrowserDialog;
struct Paths;
struct PickObject;
struct NLSceneObject;
struct SceneObjectInstance;
struct NLSection;
struct Segment;
struct NLSpecialTrack;
struct Support;
struct SupportPrefab;
struct SupportTemplate;
struct Park;
struct ParkOverlayPanel;
struct PickChangeFlags;
struct SceneObjectInstanceReferences;
struct ScriptParameterValue;
struct SupportBeamParameters;
struct SupportHandle;
enum class SpecialTrackType;
enum class TrackEditCommandType;
enum class EditorMessageIndex;
enum class EditorCommand;
enum class ScriptParameterType;
struct PackageBuilderReference;
struct PickedTrackPosition;
struct SpecialTrackConnection;
struct VertexSearch;

enum class CoordinateAxis {
    none,
    x,
    y,
    z,
};

enum class PathWidthSource {
    refresh,
    slider,
    text,
    selection,
};

enum class EditorSideWindowKind {
    none,
    park,
    coaster,
    track,
    element,
    supports,
    terrain,
    scenery,
    scripting,
    paths,
    import_export,
};

struct EditorViewOverlay {
    engine::FilePath image;
    std::shared_ptr<engine::Texture> texture;
    std::int32_t width = 0;
    std::int32_t height = 0;
};

struct EditorSupportSettings {
    double rail_connector_size = 0;
    std::int32_t color = 0;
    float beam_rotation_degrees = 0;
    engine::Vector2<float> beam_size;
    float footer_rotation_degrees = 0;
    float footer_height_offset = 0;
    float start_extension = 0;
    float end_extension = 0;
    float beam_offset = 0;
    float start_height_offset = 0;
    float end_height_offset = 0;
    bool absolute_roll = false;
    std::uint8_t color_mode = 0;
    BeamType beam_type = BeamType::none;
    FooterConnectionStyle footer_connection_style = FooterConnectionStyle::simple;
    FooterType footer_base_style = FooterType::steel_box;
    std::int32_t rail_connector_style = 0;
    BeamNodeType beam_node_type = BeamNodeType::standard_node;
    std::uint8_t beam_lod_priority = 0;
    bool keeps_beam_size = false;
    std::uint8_t custom_rail_connector_size = 0;
    bool rail_connector_size_editable = false;
    bool dims_tunnel = false;
    bool no_start_cap = false;
    bool no_end_cap = false;
    bool no_caps_for_lods = false;
    bool display_screws = false;
};

struct EditorProfileLists {
    std::vector<EditorProfileOption> coaster_entries;
    std::vector<EditorProfileEntry> beam_profiles;
    std::vector<EditorColorSourceRemap> beam_profile_remaps;
    std::vector<EditorProfileEntry> beam_styles;
    std::vector<EditorColorSourceRemap> beam_style_remaps;
    std::vector<EditorProfileEntry> color_sources;
    std::vector<EditorColorSourceRemap> color_source_remaps;
    std::vector<EditorProfileOption> support_layouts;
    std::vector<EditorSupportLayoutRemap> support_layout_remaps;
    std::vector<EditorProfileEntry> beam_node_types;
    std::vector<EditorColorSourceRemap> beam_node_type_remaps;
};

struct AltpacDialog;
struct TreeToolWindow;

struct Editor : Observer {
    explicit Editor(engine::JobState* job);
    ~Editor() override;

    void update_refresh_time();
    void notify(ObservedObject* observed, std::int32_t change) override;
    bool handle_gui_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_view_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_move_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_mirror_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_rotate_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_instance_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_overview_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_vertex_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_rollpoint_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_parameter_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_trigger_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_support_settings_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_free_node_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_prefab_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);

    std::unique_ptr<engine::gui::PressHandlers> press_handlers;
    engine::gui::HidingWindowPointer<engine::gui::Window> park_side_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> coaster_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> track_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> element_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> supports_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> terrain_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> scenery_window;
    std::array<engine::gui::HidingWindowPointer<engine::gui::Window>, 2> reserved_side_windows;
    engine::gui::HidingWindowPointer<engine::gui::Window> import_export_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> paths_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> scripting_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> toolbar_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> status_window;
    std::array<engine::gui::HidingWindowPointer<engine::gui::Window>, 12> panel_windows;
    std::array<engine::gui::HidingWindowPointer<engine::gui::Window>, 2> edit_windows;
    engine::IntrusivePointer<EditorViews> views;
    std::array<engine::gui::HidingWindowPointer<engine::gui::Window>, 2> terrain_dialogs;
    engine::gui::HidingWindowPointer<engine::gui::Window> scenery_object_editor_window;
    std::unique_ptr<EditorWindowSlotOwner> material_editor_owner;
    std::unique_ptr<AltpacDialog> alt_pac_tool;
    engine::gui::HidingWindowPointer<engine::gui::Window> environment_editor_window;
    std::unique_ptr<TreeToolWindow> tree_tool;
    engine::IntrusivePointer<BitmapCache> bitmap_cache;
    std::unique_ptr<EditorGridRenderer> grid_renderer;
    std::array<EditorMessage, 53> messages;
    engine::FilePath scenery_path;
    engine::FilePath shown_support_prefab_path;
    SupportPrefab* chosen_support_prefab = nullptr;
    std::unique_ptr<EditorPathList> path_list;
    double accumulated_paste_offset = 0;
    engine::IntrusivePointer<engine::RefObject> active_edit_view;
    EditorSelectionRectangle selection_rectangle{};
    EditView* hover_view = nullptr;
    engine::IntrusivePointer<EditView> mouse_look_view;
    PerspectiveCommonView* mouse_look_camera = nullptr;
    bool mouse_look_flag = false;
    bool tool_drag_active = false;
    engine::Plane<float> drag_plane{};
    engine::Vector3<float> first_buffer_corner{};
    engine::Vector3<float> drag_pivot{};
    engine::gui::Point drag_start_point{};
    PickMoveType pick_move_type = PickMoveType::none;
    std::int64_t hovered_pick_index = 0;
    engine::Vector3<float> pick_hint{};
    engine::Vector3<float> second_buffer_corner{};
    std::unique_ptr<SupportHandle> beam_start_handle;
    std::int32_t command_group_depth = 0;
    std::string hovered_pick_description;
    std::string hint_text;
    std::array<std::unique_ptr<EditObject>, 7> edit_objects;
    std::int32_t vertex_tool_vertex_index = -1;
    std::int32_t vertex_tool_track_index = -1;
    bool vertex_tool_special_track_hovered = false;
    bool vertex_preview_shown = false;
    std::unique_ptr<EditObject> hover_edit_object;
    SpecialTrackType chosen_special_track_type{};
    void const* hovered_pick_object = nullptr;
    std::array<engine::IntrusivePointer<engine::RefObject>, 5> pending_commands;
    std::shared_ptr<engine::Shader> selection_shader;
    std::shared_ptr<engine::Shader> view_overlay_shader;
    std::shared_ptr<engine::Shader> overlay_shader;
    engine::IntrusivePointer<Park> park;
    engine::IntrusivePointer<NLCoaster> coaster;
    std::array<EditorViewOverlay, 5> view_overlays;
    engine::gui::HidingWindowPointer<ParkOverlayPanel> overlay_panel;
    EditorSideWindowKind side_window_kind = EditorSideWindowKind::none;
    EditorToolMode tool_mode = EditorToolMode::none;
    engine::gui::Window* active_side_window = nullptr;
    TerrainGridIndex first_vertex;
    std::int32_t terrain_modify_last_y = 0;
    bool terrain_marker_value = false;
    TerrainGridIndex second_vertex;
    std::int32_t terrain_layer_index = 0;
    std::int32_t terrain_influence_size = 0;
    std::int32_t terrain_intensity = 0;
    bool terrain_marker_pressed = false;
    bool terrain_auto_smooth = false;
    bool scenery_add_on_plane = false;
    bool skips_reflection_cube_map = false;
    bool refresh_view_pending = false;
    bool refresh_second_pending = false;
    bool refresh_first_pending = false;
    bool refresh_third_pending = false;
    bool refresh_menu_pending = false;
    bool redraw_pending = false;
    bool filling_menu_panel = false;
    bool filling_instance_panel = false;
    bool filling_trigger_panel = false;
    bool filling_parameter_panel = false;
    bool filling_roll_panel = false;
    bool filling_vertex_panel = false;
    bool path_width_locked = false;
    std::uint32_t last_refresh_milliseconds = 0;
    engine::IntrusivePointer<engine::RefObject> repaint_callback;
    engine::IntrusivePointer<engine::RefObject> selected_pick_object;
    std::int64_t selected_pick_index = -1;
    EditorSupportSettings support_settings;
    std::array<double, 3> support_parameters{};
    engine::FilePath support_prefab_path;
    bool filling_support_panels = true;
    bool filling_support_settings_panel = false;
    bool filling_free_node_panel = false;
    bool filling_prefab_panel = false;
    bool path_selection_cleared_by_right_button = false;
    EditorProfileLists profile_lists;
    std::unique_ptr<EditorToolTable> tool_table;

    void reset_state();
    void release_edit_objects();
    void attach_park(Park* park);
    void detach_park();
    bool select_park_coaster();
    bool set_coaster(NLCoaster* coaster);
    void finish_park_load();
    void place_cameras(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up);
    bool confirm_close(engine::JobState* job);
    bool query_close();
    void refresh_panels();
    void refresh_for_coaster(NLCoaster* coaster);
    void update_idle(std::uint32_t time);
    void key_event(std::int32_t key, std::int32_t scan_code, std::int32_t action);
    void mouse_click(std::int32_t button, std::int32_t pressed, engine::gui::Point const* position);
    void layout_windows();
    void recreate_windows();
    void initialize(engine::JobState* job, Park* park);
    void prepare_render(engine::RendererContext* context);
    void render_overlay(engine::RendererContext* context, engine::ViewState* view_state);
    void draw_terrain_overlay_vertex(engine::DynamicDraw* draw, Terrain* terrain, std::int32_t x, std::int32_t z, bool flat_influence);
    void show_save_notice();
    void show_overlay_panel();
    void commit_reference(engine::RefObject* reference);
    void reset_initial_position();
    void set_initial_position();
    void recompute_background();
    void prepare_path_list();
    void toggle_coaster_frozen();
    void delete_coaster();
    void coaster_new();
    void execute_command(engine::JobState* job, NLCommand* command);
    void begin_command_group(engine::JobState* job);
    void end_command_group(engine::JobState* job, char const* name);
    void park_settings();
    void commit_pending_changes();
    void open_scenery_object(engine::FilePath const* path);
    void show_park_tab();
    void show_coaster_tab();
    void show_track_tab();
    void show_element_tab();
    void show_supports_tab();
    void show_terrain_tab();
    void show_scenery_tab();
    void show_paths_tab();
    void finish_construction();
    void shutdown();
    void load_texture_lists();
    engine::gui::Window* obtain_status_window();
    void create_menu();
    void set_tool_mode(EditorToolMode mode);
    void apply_menu_icons(engine::IntrusivePointer<engine::gui::MenuItemMenu>* menu);
    void apply_window_icons(engine::gui::Window* window);
    engine::gui::Window* obtain_toolbar();
    EditorViews* obtain_views();
    void refresh_coaster_window();
    void refresh_terrain_tools();
    void clear_commands();
    void apply_instance_panel();
    void choose_script_parameter_file(std::int32_t index);
    void choose_user_texture(std::int32_t index);
    void set_special_track_text(engine::gui::View* view) const;
    void update_menu_panel();
    void update_mode_hint(EditorModeHint hints, std::uint64_t selected_count, bool first, NLSection* section, bool second,
                          Segment* segment, bool third, Support* pick_object);
    void update_first_panel();
    void update_third_panel();
    void update_second_panel();
    void update_undo_redo_menu();
    void update_copy_paste_menu(bool scene_objects_selected, bool supports_selected);
    void update_vertex_panel();
    void update_roll_panel();
    void update_parameter_panel();
    void update_trigger_panel(bool preserves_input);
    void update_free_node_panel();
    void update_scenery_object_panel();
    void update_scenery_tree_panel();
    void update_object_overview_window_buttons();
    void update_scenery_object();
    void update_support_panel();
    void apply_support_settings(PickChangeFlags const* changes, bool changes_rail_connector_type, bool changes_rail_connector_size);
    void clear_generated_supports();
    void atomize_prefabs();
    void beam_nodes_to_free_nodes();
    void show_support_settings_panel(bool toggles);
    void show_free_node_panel(bool toggles);
    void show_prefab_panel(bool toggles);
    void set_free_node_position(CoordinateAxis axis, double value);
    void choose_prefab(bool from_panel);
    void generate_wooden_supports();
    void update_support_settings_panel();
    std::uint32_t selected_support_color(std::uint32_t fallback, std::int32_t color_source) const;
    void copy_support_settings();
    void update_rail_connector_size_combo();
    void apply_trigger_panel();
    void adjust_parameter(bool relative, double value);
    void apply_vertex_panel();
    void set_vertex_weight(double weight);
    void apply_roll_point(bool angle_changed, bool relative, bool vertical_changed, bool vertical, bool strict_changed, bool strict, double angle_delta);
    void remove_lateral_g_force();
    void apply_roll_angle();
    void show_instance_panel();
    void show_vertex_panel(bool toggles);
    void show_rollpoint_panel(bool toggles);
    void show_parameter_panel(bool toggles);
    void show_trigger_panel(bool toggles);
    engine::gui::Window* obtain_overview_panel();
    void update_view_panel(engine::JobState* job);
    engine::IntrusivePointer<engine::gui::SystemCursor> view_cursor();
    bool view_double_click(EditView* edit_view, std::int32_t button, engine::gui::Point const* point);
    void add_beam_tool_moved(EditView* edit_view, engine::gui::Point const* point, bool pressed);
    void path_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void refresh_paths_side_window();
    void add_path_tool_moved(EditView* edit_view, engine::gui::Point const* point);
    void add_path_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void rotate_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void rotate_tool_moved(EditView* edit_view, engine::gui::Point const* point, bool pressed);
    bool pick_scenery_surface(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                              engine::Vector3<float>* position, engine::Vector3<float>* rotation);
    bool pick_scenery_terrain_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                                       engine::Vector3<float>* position, float* distance);
    bool pick_scenery_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                               engine::Vector3<float>* position);
    void add_scenery_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers);
    bool reset_selection();
    bool select_pick_objects_in_frustum(engine::ViewState const* view_state, engine::Frustum const* frustum, bool deselects, bool includes_locked);
    bool hover_pick_object(PickObject* object, std::int64_t index, double distance);
    bool select_modify_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void select_modify_tool_moved(EditView* edit_view, engine::gui::Point const* point, bool pressed, bool shift_pressed, bool shortcut_pressed);
    void move_selected_pick_objects(engine::Vector3<float> const* direction, float distance);
    PickMoveType first_supported_move_type(PickObject* object, std::int64_t index);
    void remember_selected_pick_object(PickObject* object, bool make_primary);
    void add_special_track_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    bool pick_support_node_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                                    engine::Vector3<float>* position);
    bool pick_footer_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                              engine::Vector3<float>* position);
    void add_support_node_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                                      BeamNodeType node_type);
    void add_free_node_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void add_footer_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void add_beam_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void add_support_prefab_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                                        std::int32_t click_paste);
    void paint_terrain_layer_tool(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, bool erase);
    void paint_terrain_layer_tool_moved(EditView* edit_view, engine::gui::Point const* point);
    void modify_terrain_markers_tool_moved(EditView* edit_view, engine::gui::Point const* point, bool option);
    void terrain_markers_tool(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, bool pressed_event);
    void modify_terrain_markers_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    bool view_tool_double_click(EditView* edit_view, engine::gui::Point const* point, bool second_button, bool shift_pressed);
    void add_tool_menu_item(engine::IntrusivePointer<engine::gui::MenuItemMenu>* menu, EditorToolMode tool, std::vector<EditorToolMode>* tools);
    void open_tool_menu();
    bool pick_separator_track_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                                       std::int32_t* coaster_index, std::int32_t* custom_track_index, double* position);
    bool pick_support_track_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                                     std::int32_t* coaster_index, std::int32_t* custom_track_index, double* position);
    void add_rail_node_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void add_roll_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void add_sec_type_separator_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void add_seg_style_separator_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void add_four_dimensional_parameter_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void add_track_trigger_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void vertex_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers, EditorToolMode mode);
    void vertex_tool_moved(EditView* edit_view, engine::gui::Point const* point, EditorToolMode mode);
    bool view_key_down(EditView* edit_view, std::int32_t key, std::int32_t modifiers, std::int32_t action, engine::gui::Point const* point);
    bool view_mouse_wheel(engine::gui::WheelMotion const* motion);
    bool view_mouse_button(EditView* edit_view, std::int32_t button, std::int32_t state, engine::gui::Point const* point, std::uint8_t const* modifiers);
    void view_mouse_moved(EditView* edit_view, engine::gui::Point const* point);
    void render_selection_rectangle(engine::RendererContext* context, EditView* edit_view);
    void render_view_overlay(engine::RendererContext* context, EditView* edit_view, engine::ViewState const* view_state);
    void render_view_grid(engine::RendererContext* context, EditView* edit_view, engine::ViewState const* view_state, engine::gui::Rect const* visible_rectangle);
    void render_view(engine::RendererContext* context, engine::MainView* view, engine::RenderFrameParameters* parameters);
    void configure_view(std::int32_t index, std::int32_t initiated_by_gui, EditorViewMode const* mode, EditViewDrawOptions const* draw_options,
                        std::int32_t refresh_everything);
    void delete_selection();
    bool window_key_down(std::int32_t key, std::int32_t modifiers, std::int32_t action);
    void coaster_properties();
    bool vertex_selection_available() const;
    void on_choose_special_track();
    engine::gui::Window* obtain_mirror_window();
    engine::gui::Window* obtain_rotate_window();
    void show_rotate_window();
    engine::gui::Window* obtain_move_window();
    void create_dispatcher();
    void on_connect();
    void set_all_coasters_frozen(bool freeze);
    engine::gui::Window* obtain_formula_element_dialog();
    engine::gui::Window* obtain_force_vector_designer_dialog();
    void add_element();
    void save_track_element();
    void depump();
    void file_save();
    void file_close();
    void file_new();
    void file_end();
    void file_open();
    void gui_undo();
    void gui_redo();
    void import_coaster();
    void on_make_straight(bool two_dimensional);
    void file_save_package();
    void file_extract_package();
    void paste();
    void set_path_width(PathWidthSource source, std::int32_t value, float width);
    void execute_plugin();
    void file_preferences();
    void update_recent_file_menu();
    engine::FilePath choose_scene_object_path(engine::FilePath const& initial_path);
    void scenery_choose();
    void replace_selected_scene_objects();
    SceneObjectInstanceReferences iterate_all_selected_instances_from_scenery_overview_tree(std::function<bool(SceneObjectInstance*)> const& filter);
    SceneObjectInstanceReferences collect_scenery_instances(std::function<bool(SceneObjectInstance*)> const& filter);
    void update_selection_from_object_overview(std::int32_t index, bool toggle, bool extend);
    void refresh_views_and_menu();
    void reload_scenery_with_messages(NLSceneObject* scene_object, bool restore_selection);
    void delete_invalid_scenery_references();
    void open_scene_object_editor(engine::FilePath const* path);
    void scenery_reload();
    bool reload_scene_object_instances(engine::JobState* job, NLSceneObject* scene_object, bool restore_selection);
    void on_section_type();
    engine::IntrusivePointer<NLCoaster> retain_coaster();
    engine::IntrusivePointer<NLCoaster> retain_first_listed_coaster();
    void refresh_coaster_state();
    void select_path_texture(std::int32_t index);
    void select_marker_area(std::int32_t influence_size);
    void select_terrain_layer(std::int32_t index);
    void select_coaster_index(std::int32_t index);
    void select_initial_view(std::int32_t index);
    void on_split_up();
    void terrain_smooth();
    void terrain_flatten();
    void terrain_autopaint();
    void terrain_settings();
    void terrain_generate();
    void terrain_set_height();
    void terrain_from_scenery();
    void show_material_window(engine::FilePath const* path);
    void show_environment_editor();
    void section_settings();
    void segment_settings();
    void special_track_properties();
    void read_script_parameter(engine::gui::Window* panel, std::int32_t parameter_index, ScriptParameterType type, ScriptParameterValue* value);
    void add_tool_commands(engine::gui::PressHandlers* handlers);
    void add_developer_commands(engine::gui::PressHandlers* handlers);
    void connect_special_tracks(engine::JobState* job, NLSpecialTrack* start_special_track, std::int32_t start_index, NLSpecialTrack* end_special_track,
                                std::int32_t end_index);
    void assign_messages();
    void initialize_scalars();
    void initialize_block();
    void create_repaint_callback();
    engine::gui::Window* install_edit_dialog(std::size_t index, engine::gui::Window* created);
    bool has_active_edit_reference() const;
    void refresh_after_history_step();
    void import_park_coasters(engine::JobState& job, engine::FilePath const& path);
    void apply_chosen_path(std::vector<engine::FilePath> const& chosen, char const* format, std::int32_t index);
    void apply_tool_window_messages(engine::gui::Window* window);
    void update_side_window(bool wireframe_hidden, std::string& straight_text);
    engine::gui::Window* obtain_side_window();
    void update_scenery_object_properties();
    void update_vertex_properties();
    void update_roll_properties();
    void update_parameter_properties();
    void update_trigger_properties();
    void update_toolbar_menus(engine::gui::Window* toolbar);
    SceneObjectInstance* single_selected_scene_object() const;
    char const* tool_hint(engine::gui::View* label);
    bool draw_path_preview(engine::JobState* job_state, Paths* paths);
    void release_group_draw_objects();
    bool update_coaster_edit_objects(engine::IntrusivePointer<NLCoaster> const& reference);
    void collect_and_write_package();
    bool coaster_selection_available() const;
    void set_history_item(engine::gui::MenuItem* item, char const* plain_text, char const* prefix, bool (CommandReceiver::*available)() const,
                          char const* (CommandReceiver::*name)() const);
    PathTextureSelection const* path_selection();
    void populate_profile_lists();
    void open_recent_park(std::int32_t index);
    void install_rotate_command(engine::IntrusivePointer<NLCommand>& created);
    void remove_scene_object_memento(SceneObjectInstance* instance, std::vector<engine::IntrusivePointer<engine::RefObject>>& mementos, std::int32_t index);
    void place_scene_object(EditView* edit_view, engine::gui::Point const* point, engine::JobState& job, std::shared_ptr<NLSceneObject> const& scene_object);
    void set_selected_pick_object(engine::RefObject* pick_object);
    void mark_all_panels_changed();
    void update_hint_state(EditorModeHint hints);
    SupportBeamParameters beam_parameters_from_settings(SupportHandle const& start, SupportHandle const& end) const;
    void remember_picked_position(engine::Vector3<float> const& position, engine::Vector3<float>* result);
    void run_track_edit_command(TrackEditCommandType type);
    void place_clipboard_template(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, SupportTemplate const* support_template);
    void paste_clipboard(EditView* edit_view, engine::gui::Point const* point, std::int32_t action);
    void show_changed_side_window(engine::gui::Window* (Editor::*obtain_window)(), EditorSideWindowKind kind);
    void show_side_window(engine::gui::Window* (Editor::*obtain_window)(), EditorSideWindowKind kind);
    engine::gui::Window* create_park_side_window();
    engine::gui::Window* create_coaster_side_window();
    engine::gui::Window* create_track_side_window();
    engine::gui::Window* create_element_side_window();
    engine::gui::Window* create_supports_side_window();
    engine::gui::Window* create_terrain_side_window();
    engine::gui::Window* create_scenery_side_window();
    engine::gui::Window* create_scripting_side_window();
    engine::gui::Window* create_paths_side_window();
    engine::gui::Window* create_import_export_side_window();
    static void fit_scroll_view_content(engine::gui::Window* window);
    template <typename... Indices>
    void apply_messages(engine::gui::Window* window, char const* identifier, Indices... indices);
    EditorMessage& message(EditorMessageIndex index);
    EditorToolNames tool_names(EditorToolMode tool) const;
    engine::gui::Window* obtain_support_settings_panel();
    engine::gui::Window* obtain_free_node_panel();
    engine::gui::Window* obtain_prefab_panel();
    engine::gui::Window* obtain_instance_panel();
    static void color_axis_labels(engine::gui::Window* panel, std::initializer_list<std::string_view> quantities);
    engine::gui::Window* obtain_vertex_panel();
    engine::gui::Window* obtain_rollpoint_panel();
    engine::gui::Window* obtain_parameter_panel();
    engine::gui::Window* obtain_trigger_panel();
    void mouse_move(engine::gui::Point const* position);
    void import_scenery();
    void import_supports();
    EditObject* obtain_edit_object(std::size_t index);
    bool handle_hovered(engine::Entity const* entity, std::initializer_list<std::int64_t> handles) const;
    static Park* current_park();
    static Terrain* current_terrain();
    Paths* park_paths() const;
    bool handle_path_texture_selection(engine::gui::ObjectEventData const* data);
    void apply_to_instances(SceneObjectInstanceReferences const& instances, engine::IntrusivePointer<NLCommand> (*create)(Park*, std::int32_t, bool), bool value, char const* name);
    engine::RefObject* create_event_callback(bool (Editor::*handler)(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data));
    void refresh_edit_views();
    void show_picked_support_panel(Support* support);
    void add_edit_menu(engine::gui::MenuBarView* menu_bar);
    bool pick_track_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t* coaster_index, std::int32_t* custom_track_index,
                             double* position);
    void connect_from_special_track(engine::JobState* job);
    void update_vertex_preview(EditView* edit_view, engine::gui::Point const* point, bool uses_free_ends);
    void configure_view_mode(EditView* edit_view, EditorViewType mode_value);
    void center_view_on_selection(EditView* edit_view);
    void show_side_window_tab(EditorSideWindowKind kind);
    bool clear_path_selection_on_right_button(std::int32_t action);
    void remember_edit_view(EditView* edit_view);
    void draw_selection_gizmo(engine::JobState* job, EditObjectGroup& group, std::uint32_t pixel_size);
    void show_track_panel(std::size_t index, bool Editor::* guard, engine::gui::Window* (Editor::*obtain)(), bool toggles);
    void show_support_panel(bool toggles, std::size_t panel_index, bool Editor::* guard, engine::gui::Window* (Editor::*obtain)());

private:
    template <typename... Indices>
    void apply_tool_messages(engine::gui::Window* window, EditorToolMode tool, Indices... indices);
    void update_terrain_window();
    void update_park_window();
    void update_scenery_window();
    void update_coaster_window(bool wireframe_hidden);
    void update_import_export_window();
    void update_track_window(std::string& straight_text);
    void update_element_window();
    void update_supports_window();
    static bool is_panel_shown(engine::gui::Window const* window);
    static void apply_messages_to_object(engine::gui::Window* window, char const* identifier, EditorMessage* const* messages, std::size_t count);
    EditorMessage& message(std::size_t index);
    template <typename Entry>
    static void fill_combo(engine::gui::Window* window, char const* identifier, std::vector<Entry> const& entries);
    void fill_color_source_combo(engine::gui::Window* window, char const* identifier);
    static std::uint8_t profile_entry_value(std::vector<EditorProfileEntry> const& entries, std::int32_t index);
    static std::int32_t support_layout_kind(std::vector<EditorProfileOption> const& layouts, std::int32_t index);
    static std::int32_t profile_index(std::vector<EditorProfileEntry> const& entries, std::vector<EditorColorSourceRemap> const& remaps, std::uint32_t value);
    static std::int32_t support_layout_index(std::vector<EditorProfileOption> const& entries, std::vector<EditorSupportLayoutRemap> const& remaps,
                                             std::int32_t value);
    engine::gui::Window* load_panel(std::size_t index, bool (Editor::*handler)(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data), char const* panel_path);
    static void place_panel(engine::gui::Window* window, std::string_view uuid, bool restores_size);
    static std::string_view panel_window_uuid(std::size_t panel_index);
    void remember_panel_rects() const;
    void refresh_path_views();
    bool handle_check_box_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    void show_tab_by_identifier(std::string const& identifier);
    bool handle_tab_selection(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool handle_selection_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    template <typename Control>
    static bool is_source(engine::IntrusivePointer<Control> const& control, engine::gui::GUIObject const* source);
    void finish_view_change(EditView* view);
    bool handle_view_selection(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    void set_other_views_value(EditView* edited, engine::IntrusivePointer<engine::gui::TextFieldView> EditView::*field, double value);
    bool handle_view_number(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    void show_display_menu(EditView* view);
    void hide_unshown_layers(EditView* view, std::uint32_t previous_mask);
    bool confirm_view_display(EditView* view, EditViewLayer required, bool needs_spline);
    bool handle_view_pressed(engine::gui::GUIObject* source);
    static void show_edit_message(char const* text);
    engine::IntrusivePointer<engine::gui::TreeView> overview_tree();
    void change_selected_instances(std::function<bool(SceneObjectInstance*)> const& filter, engine::IntrusivePointer<NLCommand> (*create)(Park*, std::int32_t, bool), bool value, char const* name);
    void edit_selected_scene_object();
    void choose_selected_scene_object();
    void show_properties_of_selected_item();
    void reload_selected_item();
    void delete_selected_items();
    bool handle_overview_button(engine::gui::GUIObject* source);
    bool handle_overview_item_activated(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    static bool handle_overview_item_opened(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    static bool matches_trigger_path(Park* park, std::string const& text);
    static bool matches_block_path(Park* park, std::string const& text);
    static bool matches_special_track_path(Park* park, std::string const& text);
    template <typename Matches>
    void resolve_reference_parameter(engine::gui::Window* panel, char const* identifier, std::int32_t chosen, ScriptParameterValue* value, Matches matches);
    static bool is_apply_press(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    void add_command(engine::gui::PressHandlers* handlers, char const* identifier, EditorCommand command);
    template <typename Element>
    void load_and_add_element(engine::JobState& job, engine::FilePath const& path);
    static bool has_prefix_and_suffix(std::string const& identifier, char const* prefix, char const* suffix);
    template <typename Identifiers>
    static bool has_any_identifier(engine::gui::GUIObject* source, Identifiers const& identifiers);
    static void set_view_rect(engine::gui::View* view, float ui_scale);
    void write_chosen_package(engine::JobState& job, PackageBuilderReference& builder, engine::FilePath const& chosen);
    void choose_and_write_package(engine::JobState& job, PackageBuilderReference& builder);
    void import_instance(Park* imported_park, engine::JobState& job, engine::XMLTagElement* instance_tag, std::shared_ptr<NLSceneObject> const& defined_object,
                         engine::FilePath const& directory);
    static void show_empty_selection(engine::gui::Window* panel, engine::gui::View* base_view);
    static void reset_scenery_object_views(engine::gui::Window* window, engine::gui::View* base_view, std::int32_t color_row_count);
    static void fill_parameter_views(engine::gui::Window* panel, SupportPrefab const* prefab, std::array<double, 3> const& values, std::string& label);
    static void refresh_prefab_preview(engine::gui::Window* panel, engine::JobState& job, engine::FilePath const& prefab_path, SupportPrefab const* prefab,
                                       std::array<double, 3> const& values, std::string& label);
    template <typename Command>
    void install_command(std::size_t index);
    static void add_file_menu(engine::gui::MenuBarView* menu_bar);
    bool coaster_available() const;
    bool locate_track_position(engine::IntrusivePointer<PickObject> const& pick, std::int64_t index, double distance, engine::Vector3<float> const& hit_position,
                               PickedTrackPosition& located);
    engine::Vector3<double> second_corner_position() const;
    void search_free_ends(EditView* edit_view, engine::Vector3<float> const& query, VertexSearch& search);
    void search_nearest_segment(EditView* edit_view, engine::Vector3<float> const& query, VertexSearch& search);
    void show_vertex_preview(engine::Vector3<float> const* start, engine::Vector3<float> const* end, bool single_line, engine::Vector3<float> const* hint,
                             EditView* edit_view, engine::gui::Point const* point);
    static void attach(engine::gui::View& view, bool left, bool right, bool top, bool bottom, std::int32_t left_margin, std::int32_t right_margin,
                       std::int32_t top_margin, std::int32_t bottom_margin);
    static engine::IntrusivePointer<NLCommand> create_track_edit_command(TrackEditCommandType type, Park* park, std::int32_t coaster_index);
    static SpecialTrackConnection const& checked_connection(std::vector<SpecialTrackConnection> const& connections, std::size_t index);
    static void create_scene_object_file(MultiBrowserDialog* dialog, engine::JobState& job, engine::FilePath& chosen);
};

inline std::unique_ptr<Editor> editor_instance;

inline bool alternate_view_movement = false;
bool input_blocked();
void enter_input_block();
void leave_input_block();

bool save_editor_park(engine::JobState* job, Park* park, bool interactive);
}
