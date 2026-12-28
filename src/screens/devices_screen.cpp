#include "screens/devices_screen.hpp"
#include "screens/ui_theme.hpp"

namespace infinity {

using namespace pixelzero;
using namespace infinity::ui;

Widget build_devices_screen(InfinityStore& store) {
    int sub = store.devices_subtab();
    auto peers = store.engine().discovered_peers();
    auto groups = store.engine().discovered_groups();
    auto grp = store.engine().group_snapshot();

    std::vector<Widget> body;
    body.push_back(build_page_header(
        "Devices & Groups",
        "Manage nearby LAN peers or host a multi-device Group room"
    ));

    // Segmented Tab Switcher
    auto seg_btn = [&](const std::string& label, int idx) {
        bool active = (sub == idx);
        return FlexItem(GestureDetector(
            GestureCallbacks{.on_tap = [&store, idx]() { store.set_devices_subtab(idx); }},
            Container({
                .height = 40.0f,
                .corner_radius = 10.0f,
                .color = active ? kAccent : Color{0, 0, 0, 0},
                .children = {
                    Center(Text(label, {
                        .font_size = 13.0f,
                        .weight = FontWeight::Bold,
                        .color = active ? kBg : kMuted
                    }))
                }
            })
        ));
    };

    body.push_back(Container({
        .padding = EdgeInsets::all(4.0f),
        .corner_radius = 13.0f,
        .border_width = 1.0f,
        .color = kSurface,
        .border_color = kBorder,
        .children = {
            Row({
                .gap = 4.0f,
                .children = {
                    seg_btn("Nearby (" + std::to_string(peers.size()) + ")", 0),
                    seg_btn(grp.active ? "Group Active" : ("Groups (" + std::to_string(groups.size()) + ")"), 1)
                }
            })
        }
    }));

    if (sub == 0) {
        if (peers.empty()) {
            body.push_back(Container({
                .padding = EdgeInsets::all(28.0f),
                .corner_radius = 18.0f,
                .border_width = 1.0f,
                .color = kSurface,
                .border_color = kBorder,
                .children = {
                    Column({
                        .gap = 8.0f,
                        .cross_axis = CrossAxisAlignment::Center,
                        .children = {
                            Icon(Icons.wifi, {.size = 32.0f, .color = kMuted}),
                            Text("No nearby devices detected", {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                            Text("Make sure other devices are on the same LAN with Receive mode enabled.",
                                 {.font_size = 12.5f, .color = kMuted})
                        }
                    })
                }
            }));
        } else {
            for (const auto& p : peers) {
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
                                build_avatar(p.avatar_color, 46.0f),
                                FlexItem(Column({
                                    .gap = 2.0f,
                                    .cross_axis = CrossAxisAlignment::Start,
                                    .children = {
                                        Text(p.name, {.font_size = 15.0f, .weight = FontWeight::Bold, .color = kText}),
                                        Text(p.os + "  |  " + p.host, {.font_size = 12.0f, .color = kMuted})
                                    }
                                })),
                                build_pill("ONLINE", kSuccess)
                            }
                        })
                    }
                }));
            }
        }
    } else {
        if (grp.active) {
            std::vector<Widget> room_children;
            room_children.push_back(Row({
                .main_axis = MainAxisAlignment::SpaceBetween,
                .cross_axis = CrossAxisAlignment::Center,
                .children = {
                    FlexItem(Column({
                        .gap = 2.0f,
                        .cross_axis = CrossAxisAlignment::Start,
                        .children = {
                            Text(grp.room_name, {.font_size = 18.0f, .weight = FontWeight::Bold, .color = kText}),
                            Text(grp.status_text, {.font_size = 12.5f, .color = kMuted})
                        }
                    })),
                    build_pill(grp.in_transfer_mode ? "TRANSFER MODE" : "LOBBY",
                               grp.in_transfer_mode ? kSuccess : kAccent)
                }
            }));

            room_children.push_back(Text("Members (" + std::to_string(grp.members.size()) + ")",
                                         {.font_size = 13.0f, .weight = FontWeight::Bold, .color = kMuted}));
            for (const auto& m : grp.members) {
                room_children.push_back(Container({
                    .padding = EdgeInsets::all(12.0f),
                    .corner_radius = 12.0f,
                    .color = kSurfaceHi,
                    .children = {
                        Row({
                            .gap = 10.0f,
                            .cross_axis = CrossAxisAlignment::Center,
                            .children = {
                                build_avatar(m.avatar_color, 38.0f),
                                FlexItem(Column({
                                    .gap = 2.0f,
                                    .cross_axis = CrossAxisAlignment::Start,
                                    .children = {
                                        Text(m.name, {.font_size = 14.0f, .weight = FontWeight::SemiBold, .color = kText}),
                                        Text(m.os + "  |  " + m.host, {.font_size = 11.5f, .color = kMuted})
                                    }
                                }))
                            }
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
                        .corner_radius = 12.0f,
                        .border_width = 1.0f,
                        .color = kSurfaceHi,
                        .border_color = kWarning.with_alpha(95),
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
                                            Text(req.peer.os + " wants to join", {.font_size = 11.5f, .color = kMuted})
                                        }
                                    })),
                                    Button({
                                        .label = "Reject",
                                        .width = 74.0f,
                                        .height = 34.0f,
                                        .corner_radius = 10.0f,
                                        .color = kDanger.with_alpha(38),
                                        .text_color = kDanger,
                                        .on_tap = [&store, rid]() { store.engine().respond_to_join_request(rid, false); }
                                    }),
                                    Button({
                                        .label = "Accept",
                                        .width = 74.0f,
                                        .height = 34.0f,
                                        .corner_radius = 10.0f,
                                        .color = kSuccess,
                                        .text_color = kBg,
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
                    .corner_radius = 14.0f,
                    .color = kAccent,
                    .text_color = kBg,
                    .on_tap = [&store]() { store.engine().start_group_transfer_mode(); }
                }));
            } else if (grp.in_transfer_mode) {
                room_children.push_back(Button({
                    .label = "Pick & Send Files to All Members",
                    .height = 48.0f,
                    .corner_radius = 14.0f,
                    .color = kSuccess,
                    .text_color = kBg,
                    .on_tap = [&store]() {
                        auto res = native::FilePicker::pick_files({}, true);
                        if (res.has_value() && !res->empty()) {
                            store.engine().send_files_to_group(*res);
                        }
                    }
                }));
            }

            room_children.push_back(Button({
                .label = grp.is_host ? "Close Group" : "Leave Group",
                .height = 44.0f,
                .corner_radius = 12.0f,
                .color = kDanger.with_alpha(32),
                .text_color = kDanger,
                .on_tap = [&store]() { store.engine().leave_group(); }
            }));

            body.push_back(Container({
                .padding = EdgeInsets::all(20.0f),
                .corner_radius = 20.0f,
                .border_width = 1.0f,
                .color = kSurface,
                .border_color = kAccent.with_alpha(95),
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
                .padding = EdgeInsets::all(18.0f),
                .corner_radius = 18.0f,
                .border_width = 1.0f,
                .color = kSurface,
                .border_color = kBorder,
                .children = {
                    Column({
                        .gap = 12.0f,
                        .cross_axis = CrossAxisAlignment::Stretch,
                        .children = {
                            Text("Create a Group Room", {.font_size = 16.0f, .weight = FontWeight::Bold, .color = kText}),
                            Text("Broadcast your group via mDNS so nearby devices can request to join. Any member can send files to everyone else at once.",
                                 {.font_size = 12.5f, .color = kMuted}),
                            Row({
                                .gap = 10.0f,
                                .cross_axis = CrossAxisAlignment::Center,
                                .children = {
                                    FlexItem(TextField({
                                        .key = "group_name_input",
                                        .text = store.group_name_draft,
                                        .placeholder = "Group name (e.g. Design Sync)",
                                        .leading_icon = Icons.users,
                                        .on_changed = [&store](const std::string& v) { store.group_name_draft = v; }
                                    })),
                                    Button({
                                        .label = "Create",
                                        .width = 96.0f,
                                        .height = 44.0f,
                                        .corner_radius = 12.0f,
                                        .color = kAccent,
                                        .text_color = kBg,
                                        .on_tap = [&store]() {
                                            if (store.engine().create_group(store.group_name_draft)) {
                                                showToast("Group lobby created", Icons.users, kSuccess);
                                            }
                                        }
                                    })
                                }
                            })
                        }
                    })
                }
            }));

            body.push_back(Text("Available Groups on LAN", {.font_size = 14.0f, .weight = FontWeight::Bold, .color = kMuted}));
            if (groups.empty()) {
                body.push_back(Container({
                    .padding = EdgeInsets::all(24.0f),
                    .corner_radius = 16.0f,
                    .border_width = 1.0f,
                    .color = kSurface,
                    .border_color = kBorder,
                    .children = {
                        Center(Text("No active groups discovered yet", {.font_size = 13.0f, .color = kMuted}))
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
                                        .corner_radius = 10.0f,
                                        .color = kAccent,
                                        .text_color = kBg,
                                        .on_tap = [&store, g]() {
                                            showToast("Sent join request to " + g.room_name, Icons.users, kAccent);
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
    }

    return ScrollView({
        .key = "devices_scroll",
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
