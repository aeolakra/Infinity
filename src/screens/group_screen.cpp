#include "screens/group_screen.hpp"
#include "screens/ui_theme.hpp"

#include <thread>

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

Widget build_group_screen(InfinityStore& store) {
    auto groups = store.engine().discovered_groups();
    auto grp = store.engine().group_snapshot();
    Color accent = accent_of(store.avatar_color());
    Color on_acc = on_accent_of(store.avatar_color());

    std::vector<Widget> body;
    body.push_back(build_page_header(
        "Group Sharing",
        "Share files with multiple nearby devices at the same time",
        grp.active ? std::optional<Widget>(build_status_pill(grp.in_transfer_mode ? "Active" : "Lobby",
                                                             grp.in_transfer_mode ? accent : kWarning, true))
                   : std::nullopt
    ));

    if (grp.active) {
        std::vector<Widget> room_children;
        room_children.push_back(Column({
            .gap = 3.0f,
            .cross_axis = CrossAxisAlignment::Start,
            .children = {
                Text(grp.room_name, {.font_size = 20.0f, .weight = FontWeight::Bold, .color = kText}),
                Text(grp.status_text, {.font_size = 13.0f, .color = kMuted})
            }
        }));

        room_children.push_back(Text("Members (" + std::to_string(grp.members.size()) + ")",
                                     {.font_size = 13.0f, .weight = FontWeight::SemiBold, .color = kMuted}));
        for (const auto& m : grp.members) {
            bool is_creator = (m.id == grp.host.id);
            std::vector<Widget> member_row;
            member_row.push_back(build_avatar(m.avatar_color, 40.0f));
            member_row.push_back(FlexItem(Column({
                .gap = 2.0f,
                .cross_axis = CrossAxisAlignment::Start,
                .children = {
                    Text(m.name, {.font_size = 14.5f, .weight = FontWeight::SemiBold, .color = kText}),
                    Text(m.os + "  |  " + m.host, {.font_size = 12.0f, .color = kMuted})
                }
            })));
            if (is_creator) {
                member_row.push_back(build_pill("Host", accent));
            }
            room_children.push_back(Container({
                .padding = EdgeInsets::all(12.0f),
                .corner_radius = 14.0f,
                .color = kSurfaceHi,
                .children = {
                    Row({
                        .gap = 10.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = std::move(member_row)
                    })
                }
            }));
        }

        if (grp.is_host && !grp.pending_requests.empty()) {
            room_children.push_back(Text("Join Requests (" + std::to_string(grp.pending_requests.size()) + ")",
                                         {.font_size = 13.0f, .weight = FontWeight::Bold, .color = kWarning}));
            for (const auto& req : grp.pending_requests) {
                std::string rid = req.req_id;
                room_children.push_back(Container({
                    .padding = EdgeInsets::all(12.0f),
                    .corner_radius = 14.0f,
                    .border_width = 1.0f,
                    .color = kSurfaceHi,
                    .border_color = kWarning.with_alpha(90),
                    .children = {
                        Row({
                            .gap = 10.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                build_avatar(req.peer.avatar_color, 38.0f),
                                FlexItem(Column({
                                    .gap = 2.0f,
                                    .cross_axis = CrossAxisAlignment::Start,
                                    .children = {
                                        Text(req.peer.name, {.font_size = 14.0f, .weight = FontWeight::Bold, .color = kText}),
                                        Text(req.peer.os + " wants to join", {.font_size = 12.0f, .color = kMuted})
                                    }
                                })),
                                Button({
                                    .label = "Decline",
                                    .width = 78.0f,
                                    .height = 36.0f,
                                    .corner_radius = 18.0f,
                                    .color = Color::from_rgb(0x2C2C2E),
                                    .text_color = kText,
                                    .on_tap = [&store, rid]() { store.engine().respond_to_join_request(rid, false); }
                                }),
                                Button({
                                    .label = "Accept",
                                    .width = 78.0f,
                                    .height = 36.0f,
                                    .corner_radius = 18.0f,
                                    .color = accent,
                                    .text_color = on_acc,
                                    .on_tap = [&store, rid]() { store.engine().respond_to_join_request(rid, true); }
                                })
                            }
                        })
                    }
                }));
            }
        }

        if (!grp.in_transfer_mode && grp.is_host) {
            room_children.push_back(Button({
                .label = "Start Group Transfer Mode",
                .height = 48.0f,
                .corner_radius = 24.0f,
                .color = accent,
                .text_color = on_acc,
                .on_tap = [&store]() { store.engine().start_group_transfer_mode(); }
            }));
        } else if (grp.in_transfer_mode) {
            room_children.push_back(Button({
                .label = "Pick & Send Files to All",
                .height = 48.0f,
                .corner_radius = 24.0f,
                .color = accent,
                .text_color = on_acc,
                .on_tap = [&store]() {
                    std::thread([&store]() {
                        auto res = native::FilePicker::pick_files({}, true);
                        if (res.has_value() && !res->empty()) {
                            store.engine().send_files_to_group(*res);
                        }
                    }).detach();
                }
            }));
        }

        // Refined ghost/outlined destructive button
        room_children.push_back(Button({
            .label = grp.is_host ? "Close Group" : "Leave Group",
            .height = 46.0f,
            .corner_radius = 23.0f,
            .color = Color{0, 0, 0, 0},
            .text_color = kDanger,
            .border_color = kDanger.with_alpha(120),
            .border_width = 1.0f,
            .on_tap = [&store]() { store.engine().leave_group(); }
        }));

        body.push_back(Container({
            .padding = EdgeInsets::all(20.0f),
            .corner_radius = 20.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Column({
                    .gap = 12.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = std::move(room_children)
                })
            }
        }));
    } else {
        body.push_back(Container({
            .padding = EdgeInsets::all(20.0f),
            .corner_radius = 18.0f,
            .border_width = 1.0f,
            .color = kSurface,
            .border_color = kBorder,
            .children = {
                Column({
                    .gap = 12.0f,
                    .cross_axis = CrossAxisAlignment::Stretch,
                    .children = {
                        Text("Create a Group", {.font_size = 16.0f, .weight = FontWeight::Bold, .color = kText}),
                        Text("Start a shared room so nearby devices can request to join and send files to everyone at once.",
                             {.font_size = 13.0f, .color = kMuted}),
                        Row({
                            .gap = 10.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                FlexItem(TextField({
                                    .key = "group_name_input",
                                    .text = store.group_name_draft,
                                    .placeholder = "Group name (e.g. Studio Sync)",
                                    .leading_icon = Icons.users,
                                    .on_changed = [&store](const std::string& v) { store.group_name_draft = v; }
                                })),
                                Button({
                                    .label = "Create",
                                    .width = 98.0f,
                                    .height = 46.0f,
                                    .corner_radius = 23.0f,
                                    .color = accent,
                                    .text_color = on_acc,
                                    .on_tap = [&store, accent]() {
                                        if (store.engine().create_group(store.group_name_draft)) {
                                            showToast("Group lobby created", Icons.users, accent);
                                        }
                                    }
                                })
                            }
                        })
                    }
                })
            }
        }));

        body.push_back(Text("Nearby Groups", {.font_size = 13.5f, .weight = FontWeight::SemiBold, .color = kMuted}));
        if (groups.empty()) {
            // Light floating empty state on dark canvas (no heavy card border)
            body.push_back(Padding({
                .padding = EdgeInsets::symmetric(12.0f, 36.0f),
                .children = {
                    Column({
                        .gap = 10.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            Container({
                                .width = 58.0f,
                                .height = 58.0f,
                                .corner_radius = 29.0f,
                                .color = accent.with_alpha(18),
                                .children = { Center(icon(Icons.users, 26.0f, kMuted)) }
                            }),
                            Text("No active groups discovered yet", {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                            Text("Create one above or wait for a nearby host.", {.font_size = 13.0f, .color = kMuted})
                        }
                    })
                }
            }));
        } else {
            for (const auto& g : groups) {
                body.push_back(Container({
                    .padding = EdgeInsets::all(16.0f),
                    .corner_radius = 16.0f,
                    .border_width = 1.0f,
                    .color = kSurface,
                    .border_color = kBorder,
                    .children = {
                        Row({
                            .gap = 12.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                build_avatar(g.avatar_color, 46.0f),
                                FlexItem(Column({
                                    .gap = 2.0f,
                                    .cross_axis = CrossAxisAlignment::Start,
                                    .children = {
                                        Text(g.room_name, {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                                        Text("Host: " + g.name + "  |  " + std::to_string(g.member_count) + " member(s)",
                                             {.font_size = 12.0f, .color = kMuted})
                                    }
                                })),
                                Button({
                                    .label = "Join",
                                    .width = 76.0f,
                                    .height = 38.0f,
                                    .corner_radius = 19.0f,
                                    .color = accent,
                                    .text_color = on_acc,
                                    .on_tap = [&store, g, accent]() {
                                        showToast("Sent join request to " + g.room_name, Icons.users, accent);
                                        store.engine().join_group(g);
                                    }
                                })
                            }
                        })
                    }
                }));
            }
        }
    }

    return ScrollView({
        .key = "group_scroll",
        .padding = EdgeInsets::all(20.0f),
        .children = {
            Column({
                .gap = 16.0f,
                .cross_axis = CrossAxisAlignment::Stretch,
                .children = std::move(body)
            })
        }
    });
}

} // namespace infinity
