# Customize: the main window

Part of the [Customize reference](customize.md). Everything around a game's page: the blurred art behind the window, the rail on the left, the search box and filters, the game list, the Grid view, the toolbar at the top, and the banners and messages that pop up. Listed from back to front and left to right, the way you see them.

## Blurred art behind the window (`[backdrop]`)

A blurred, dimmed copy of the selected game's banner behind the window, fading into the background toward the bottom. The Grid view has its own copy of the strength and reach settings, under [Grid view](#backdrop-in-grid-view).

- `enabled`: turns the backdrop on or off.
- `pages`: keeps the current game's backdrop behind Library overview, Gallery and Play statistics, and frosts their cards and header buttons, even with [frost](customize-basics.md#frost-frost) off (its settings still set the look). Off by default; needs `enabled`.
- `pages_opacity`: how strongly the art shows behind those pages; 0.2 by default.
- `placeholder`: for games without banner art, show a soft color gradient instead of nothing.
- `area`: cover the whole window, or only the area right of the game list.
- `height`: how far down it reaches, as a fraction of the window's height.
- `fade_start`, `fade_curve`: where the fade into the background begins (as a fraction of the backdrop's height) and its shape; `smooth` has no visible edge.
- `dither`: fine noise in the fade that hides banding near black. 0 turns it off.
- `opacity`: how strongly the art shows. Lower is darker and subtler; this is the setting to change when every game's backdrop is too bright.
- `light_limit`: how bright light art may get before `opacity` is applied. Lower it when only games with light art are too bright; art darker than about four fifths of the limit isn't changed. 1 turns it off. Only works with a dark background color.
- `blur`, `blur_max`: how blurred it is (0–1), and the blur radius `blur = 1` means.
- `saturation`: how colorful it is; −1 is greyscale.
- `decode_size`: the width the art is loaded at. Small is faster and already soft; raise it only with little blur.
- `fade_duration`: the crossfade between games, in milliseconds. 0 switches at once.

## The rail (`[rail]`)

The narrow bar on the far left with the logo and the navigation icons.

### Bar

- `container`: draw the rail as a floating rounded panel, or as a plain full-height bar.
- `width`: the rail's width.
- `container_margin`, `container_radius`: the space around the floating panel and its roundness.
- `background`, `background_end`, `gradient_direction`: the rail's fill.
- `border`, `border_width`: the floating panel's outline.

### Logo

- `show_logo`: show the app logo at the top of the rail.
- `logo_size`, `logo_radius`: the logo's size and roundness. The rail buttons follow the size.
- `dog_background`, `dog_background_end`: the tile behind the dog. They follow the accent unless the colors set their own, and the gradient runs in `gradient_direction`.
- `dog_coat`, `dog_coat_end`: the dog's light and shaded sides.
- `dog_details`: its nose and eye.
- `dog_bark`: its barks.

The app icon (Settings → General → App icon) is the same dog in a color theme's five `dog_background`…`dog_details` colors, without the barks and with the tile's gradient always running top to bottom; under Match theme it follows your changes to them.
- `logo_hover`: the wash over the logo under the mouse or while its menu is open.

### Buttons

- `button_size`, `button_radius`: the square behind each icon (seen on hover and when selected) and its roundness.
- `icon_size`: the icons' size.
- `icon`, `icon_hover`: the icons' color, and under the mouse.
- `hover_background`: the square under the mouse.
- `selected_background`, `selected_background_end`, `selected_icon`: the selected platform or page's square and its icon. Accent colored by default.
- `status_avatar_size`, `status_avatar_hover`: the Steam friends button's profile picture when it's on the rail, and the ring around it under the mouse.

### Pinned collections

- `pin_divider`, `pin_divider_width`, `pin_divider_thickness`: the short line between the platforms and the pinned collections: its color, length and thickness (0 = no line).

### Dragging

- `drag_hold`: how long you hold a platform button still before you can drag it to a new place. 0 drags at once.
- `drag_opacity`, `drag_scale`: how faint and how big a held or dragged button is.

## The toolbar (`[toolbar]`)

The row of round buttons at the top, centered on the window (List/Grid, Overview, Gallery, Play statistics, friends…). Which buttons show is in Settings → General.

- `margin_top`: the distance from the top of the window.
- `size`, `icon_size`, `spacing`, `radius`: the buttons' size, their icons, the gap between them and their roundness.
- `icon`: the icons' color.
- `hover_background`: a button under the mouse.
- `checked_background`, `checked_background_end`, `checked_icon`: the button of the view that's open.
- `background`, `border`, `padding`, `background_radius`: the pill behind the buttons. Make `background` transparent for floating buttons.
- `drag_opacity`, `drag_scale`: a button being dragged to a new place.
- `status_avatar_size`, `status_avatar_hover`: the Steam friends button's profile picture, and the ring around it under the mouse.
- `status_size`, `status_border`, `status_border_width`: the status dot on that picture, and the ring that cuts it out of the picture.
- `status_online`, `status_away`, `status_invisible`: the dot's color when online, away, and the hollow ring when invisible.

## The notification bell (`[notifications]`)

The bell shows what needs you (a number), and, when nothing does but an update is waiting or an Import set folders aside, a dot. It sits in the toolbar, the rail or the logo, as set in Settings → General → Notifications (see [the notification center](notifications.md)). The rail's old update dot and problem dot settings are gone; a theme that still has them gets a "was removed" line under the Customize page's problems button, and these settings take their place.

### Badge

- `count_background`, `count_text`: the number's badge and its text.
- `message_count_background`, `message_count_text`: the same, when the number counts only friends who wrote and nothing needs you (Steam's blue, #1a9fff, like the "7 new" on a Messages row, which follow `message_badge_background` and `message_badge_icon` unless you set `message_new_text` or these yourself). One thing that needs you brings back `count_background`.
- `count_size`, `count_padding`, `count_font_size`: the badge's height (it is never narrower), the space left and right of the number, and its size.
- `dot_color`, `dot_size`: the dot.
- `ring_color`, `ring_width`: the ring around the badge so it reads on the button under it; 0 for none.

### Where the badge sits

- `rail_count_top`, `rail_count_right`, `rail_dot_top`, `rail_dot_right`: the badge and the dot on the rail's bell, as the distance from the button's top and right edges (negative pushes it out past the edge).
- `toolbar_count_top`, `toolbar_count_right`, `toolbar_dot_top`, `toolbar_dot_right`: the same on the toolbar's bell.
- `logo_count_top`, `logo_count_right`, `logo_dot_top`, `logo_dot_right`: the same on the logo, when the bell is in the logo menu.
- `logo_gap`: the space cut out of the logo around its badge, where the rail shows through; 0 for none.
- `menu_badge_width`, `menu_dot_right`: the badge's room at the right of the logo menu's Notifications entry, and how far in its dot sits.

### Swing

- `swing_duration`: how long the bell's swing lasts when something new needs you, in milliseconds; 0 for none. Reduce motion turns it off.
- `swing_angle`: how far it swings to the first side, in degrees; each swing after it is smaller.

### The popover

Clicking the bell opens the notification center under it. These keys, in the same `[notifications]` section, shape it; sizes are in pixels, durations in milliseconds, colors take palette names or hex.

- `popover_width`, `popover_max_height`, `open_duration`, `close_duration`, `open_scale`: its size, how long it takes to open and close, and how small it starts.
- `gap_below_toolbar`, `gap_beside_rail`, `rail_overhang`: where it sits against the bell: the space under the toolbar's bell, beside the rail's bell or the logo, and how far its bottom edge hangs below the rail bell's.
- `header_top`, `header_left`, `header_right`, `header_bottom`, `list_padding`: the space around the title, and left and right of the rows.
- `scrollbar_inset`, `scrollbar_end_inset`: the space between the scroll bar and the panel's right edge, and above and below it (so its ends stay inside the rounded corners).
- `header_button_size`: the check-for-updates and settings buttons beside the title.
- `section_height`, `section_padding`, `section_size`, `section_text`: a section's heading (Needs you, Updates, Also, Recent…): its height, the space at its sides, its text size and color.
- `time_text`, `time_opacity`, `recent_time_opacity`: the color of the time beside the title of a Recent or Messages row, of "Checked …" in the header and of the arrow on a row that opens something (Lines skipped). `recent_time_opacity` and `time_opacity` set how strongly the time (and the last-checked time) and the arrow are drawn (they are information, so dimmer than the text).
- `link_size`, `link_text`, `link_hover_lighten`: the links beside a heading (Open Steam chat, Release notes, Update all, Clear): their size and color (the heading's own, so they sit level with it; set another to make them stand out), and how much lighter they get under the mouse. The links have no background.
- `message_playing_color`, `message_online_color`, `message_offline_color`, `message_status_size`, `message_status_overhang`: the dot on a Messages row's picture for a friend who is playing, online or offline (the Friends panel's colors unless you set them), its size, and how far it sticks out past the picture's corner (0 keeps it fully inside). Someone missing from the friends list Lattis has gets it from the Steam sign-in instead, and no dot when Steam doesn't say.
- `message_badge_background`, `message_badge_icon`, `message_new_text`: Steam's blue that the bell's message number and the "7 new" on a row follow, the text on that blue, and the "7 new" itself.
- `muted_text`: the line under a row's title.
- `row_min_height`, `row_radius`, `row_padding`, `row_side_padding`, `row_gap`, `row_hover`, `row_hover_strength`: a row's height, corners, the space inside it, the gap between its icon, text and buttons, its color under the mouse, and how much of that color is drawn (half by default, so the buttons on a hovered row stay lighter than it).
- `title_size`, `detail_size`, `time_size`: the text sizes of a row's title, the line under it, and the time on a Recent row.
- `button_size`, `button_height`, `button_padding`, `button_tint_opacity`, `button_row_hover_lighten`: a row's small buttons: their text, height, the space at the sides of the text, and how strongly a button tinted with its card's color (Close Heroic, Update Lattis, Open file) is filled, and how much lighter a plain button (Update, Show) and a plain icon square get while the pointer is on its row.
- `tile_size`, `tile_radius`, `tile_icon_size`, `tile_background`, `tile_icon`, `tile_opacity`: the square behind a row's icon: its size, corners, icon size, color, icon color, and how strongly a colored one is filled.
- `warning_color`, `danger_color`, `success_color`, `accent_color`: the icon colors for what needs you, a failure (also the red card of a file that can't be read, its button), something that went well (a finished update in Recent too), and updates and progress bars.
- `needs_fill_opacity`, `needs_hover_opacity`, `needs_border_opacity`, `needs_padding`, `needs_spacing`: a card under Needs you: its tint (in its icon's color), its tint under the mouse, its outline, the space inside it, and the gap between such cards.
- `card_color`, `card_top_opacity`, `card_bottom_opacity`, `card_border_opacity`, `card_radius`, `card_padding`: the Lattis update card: its tint at the top and bottom, outline, corners, and inner space. In the Release notes window its corners follow `settings_window.card_radius`, like the other cards there.
- `kid_indent`, `kid_min_height`, `kid_tile_size`, `kid_tile_radius`: the updates inside an "N updates" row.
- `group_duration`, `collapse_duration`, `finished_hold`: how long that row takes to open and close, how long a row that was dealt with takes to fold away, and how long a finished update stays ("Updated to …") before it does.
- `bar_height`, `percent_width`: a progress bar's thickness, and the room for its percentage.
- `recent_title`: the color of a Recent row's title (the row itself is drawn in full).
- `recent_text_weight`: the weight of a Recent row's title; a name in it (the game or emulator that was updated) stays bold.
- `calm_tile_size`, `calm_tile_radius`, `calm_icon_size`, `calm_title_size`, `calm_padding`: the "All caught up" tile: its square, corners, check, title size and the space around it.
- `menu_min_width`: the narrowest the menu from a row's dots gets.

## Search box (`[search]`)

The search box above the game list, and how its neighbours sit.

- `show_filter_button`: show the filter button beside the search box.
- `show_filter_chips`: show the filters that are on as chips under the search box. The filter button gets a dot either way.
- `joined_buttons`: draw the filter and collections buttons inside the search box's background instead of as separate buttons.
- `button_spacing`: the gap between the search box and those buttons, and between the buttons.
- `placeholder`, `placeholder_color`: the hint shown while it's empty ("Search").
- `height`, `radius`: its height and roundness.
- `icon`, `icon_size`: the magnifier.
- `background`, `background_end`, `gradient_direction`: its fill.
- `hover_tint`: brightens the box under the mouse. Transparent = no hover effect.
- `border`, `border_width`: its outline at rest.
- `border_focus`, `border_width_focus`: its outline while you type.
- `text`: what you type.

## Filter button (`[filter_button]`)

The funnel button beside the search box. It copies the search box until you change it here.

- `size`, `radius`: its size and roundness.
- `icon`, `icon_size`: the funnel.
- `background`, `background_end`, `gradient_direction`, `hover_tint`: its fill and the brightening under the mouse.
- `border`, `border_width`: its outline.
- `badge`: the dot on it while a filter is on.

## Filter panel and filter chips (`[filters]`)

The panel the filter button opens (sort, group by, show, tags, More filters) and the chips under the search box naming the filters that are on.

### Panel

- `panel_width`: the panel's width.
- `panel_width_rail_hidden`: its width while the rail is hidden, when it has an extra Platforms section.
- `padding`, `spacing`: the space inside it and between its sections.
- `background`, `background_end`, `radius`, `border`, `border_width`: the panel itself. Follows `[popover]`.
- `focus_ring`, `focus_ring_width`: the outline around the control you reach with the keyboard.

### Headings and text

- `heading_color`, `heading_font_size`, `heading_uppercase`: the section headings (SORT, GROUP BY, SHOW, TAGS).
- `platforms_alphabetical`: list the Platforms section alphabetically instead of in your library's order.
- `text`: the panel's ordinary text.
- `hint_color`: hints, like the line shown when there are no tags.
- `disabled_opacity`: how faint a choice that doesn't apply is.
- `match_height`: the height of the All filters / Any filter toggle, here and in Edit collection.

### Tags

- `tag_off_opacity`: how strongly tags that aren't picked are filled with their color. Picked tags are fully filled.
- `tag_text_lightness`: how light the text of unpicked tags is, the same for every tag whatever its color.
- `tag_hover_opacity`, `tag_hover_lift`: an unpicked tag under the mouse: how much it fills and how far it rises.
- `tag_count_opacity`: how strongly the number of games shows beside a tag's name.
- `tag_spacing`: the gap between tags.
- `tag_border_width`: the outline of unpicked tags.
- `tag_search_height`: the height of the search field above the tags.

### Sort buttons

The Sort and Group by choices. The Collections popup's rows follow these.

- `sort_height`, `sort_radius`: their height and roundness.
- `sort_background`, `sort_hover`: a choice at rest and under the mouse.
- `sort_selected`, `sort_selected_text`: the chosen one and its text.

### Active filter chips

The chips under the search box, one per filter that's on.

- `chip_height`, `chip_padding`, `chip_radius`, `chip_spacing`: their height, inner space either side, roundness and the gap between them.
- `chip_font_size`, `chip_text`: their text. Tag chips use the tag's own text color.
- `chip_background`, `chip_background_end`, `gradient_direction`: their fill. Tag chips use the tag's color.
- `chip_hover_brightness`: how much brighter a chip gets under the mouse. 1 = no change.

### Excluded values

A choice that leaves games out, in the panel, in Edit collection and under the search box.

- `excluded_background`, `excluded_border`, `excluded_border_width`, `excluded_text`: its fill, outline and text. An excluded tag takes these instead of its own color, and keeps the tags' outline thickness.
- `exclude_button_size`, `exclude_button_color`, `exclude_button_background`, `exclude_button_hover_opacity`: the minus button a hovered choice offers.
- `excluded_mark`, `excluded_mark_width`, `excluded_mark_height`: the minus before its name (the count takes the same color) and the minus's size.

### More filters

The wider panel with the year and rating charts.

- `more_width`, `column_gap`: the panel's width while More filters is open, and the gap between its two columns.
- `histogram_height`: the height of the games-per-year and rating charts.
- `histogram_bar`, `histogram_bar_selected`: bars outside and inside the range you picked.
- `histogram_bar_radius`: the bars' roundness.
- `histogram_empty_opacity`: how strongly the little stub for a year or rating with no games shows.
- `slider_track`, `slider_fill`, `slider_handle`, `slider_handle_size`: the range sliders under the charts.

## Collections (`[collections]`)

The popup the collections button opens, the banner above the list while a collection is open, and the Edit collection and Import from Steam dialogs.

### Popup

- `popup_width`: the popup's width.
- `list_max_height`: the tallest the list of collections gets before it scrolls; 0 (the default) lets it grow as far as the window has room.
- `row_height`, `row_radius`, `row_spacing`: each collection's height, roundness and the gap between them.
- `row_background`, `row_hover`: a collection at rest and under the mouse.
- `row_selected`, `row_selected_text`: the collection that's open.
- `row_text`, `row_count_color`: collection names and the number of games beside them.
- `footer_height`, `footer_padding`, `footer_font_size`, `footer_icon_size`: New collection and Import from Steam, the links under the line: their height, the space at their sides and under the line, and their text and icon size.
- `footer_text`, `footer_hover_text`: those links at rest and under the mouse, where they take the `row_hover` fill.

### Edit collection dialog

- `edit_width`: the dialog's width.
- `edit_list_height`: how tall the lists of added and left-out games grow before they scroll.
- `edit_label_width`: the width of the column of rule names (Platform, Status, Rating).
- `edit_year_width`: the width of the release year fields.
- `edit_section_gap`: the space between the Library, Progress and Details groups of rules.
- `edit_section_heading`, `edit_section_heading_opacity`, `edit_section_rule`: those groups' headings and the line beside them.
- `edit_tab_text`, `edit_tab_active_text`: the tab names (Rules, Added by hand, Left out), and the open tab's.
- `edit_tab_count_opacity`: how strongly the number after a tab name shows.
- `edit_tab_indicator`, `edit_tab_indicator_height`: the line under the open tab.
- `edit_footer_background`, `edit_footer_text`: the footer with the match count and buttons.

The rule chips are the filter panel's tags and toggles, so `[filters]` styles them.

### Import from Steam dialog

- `import_list_height`: how tall the lists of Steam's collections and of games not in your library grow before they scroll.

### Lists of checks

Lists of rows with a check box each: Steam's collections, a collection's games, a mod manager's games.

- `checklist_row_height`, `checklist_row_padding`: each row's height, and the space before its check box and after its note.
- `checklist_padding`: the space around the rows inside the list's box.
- `checklist_count_color`: the count line above the list ("12 games · 3 selected"). It is left out while Select all shows and nothing narrows the list.
- `checklist_detail_color`: what follows a row's note, like a prefix's size.
- `checklist_info_percent`: how much of a row its note may take; a longer one is cut in the middle.

### Banner above the list

- `banner_height`, `banner_radius`, `banner_background`: the banner naming the open collection. Follows the list's selection bar.
- `banner_text`, `banner_count_color`: the collection's name and its number of games.
- `banner_spacing`: the gap between the banner and the list.

## Game list (`[list]`)

The list of games on the left in List view.

### Layout

- `width`: the list's width. Change this to give the game page more or less room.
- `padding`: the space left and right of the rows.
- `rail_margin`, `rail_top_margin`: the space left of the list and above it while the rail shows.
- `rail_hidden_margin`, `rail_hidden_top_margin`: the same while the rail is hidden.
- `edge_fade`: the fade where rows leave at the top and bottom as you scroll. 0 cuts them off sharply.
- `background`: the list's background. Transparent lets the backdrop show through.

### Rows

- `row_height`, `row_radius`: each row's height and roundness. Lower `row_height` fits more games.
- `row_hover`, `row_selected`: the wash over a row under the mouse, and over the selected row.
- `hover_spring`, `hover_damping`: how closely the hover highlight follows the pointer from row to row, and how much it bounces.
- `text`: game titles.
- `selected_bold`: the selected game's title in bold.
- `title_elide`: where a title too long for the list is cut: at the end, in the middle or at the start. Hover a cut title to see it whole.
- `uninstalled_opacity`: how faint games that aren't installed are (the Grid view leaves them at full strength while it is sorted by date added, as after View all in Recently added).
- `show_update_icon`, `update_icon_color`: the icon on games with an update waiting.
- `show_favorite_icon`, `favorite_icon_color`, `favorite_icon_position`: the star on favorite games, after the name (`left`) or at the row's right end (`right`).
- `running_label`, `running_color`, `running_title`: the "Running" label on a game that's running, its color, and whether the title takes that color too. Empty label = none.
- `link_color`: the "Show" link on the line that says how many games are left out.

### Icons

- `show_icons`, `icon_size`, `icon_radius`: the small game icons left of each title.
- `icon_placeholder_saturation`, `icon_placeholder_lightness`, `icon_placeholder_text`: the colored square with a letter shown for a game without icon art. Its hue is the game's own; these set how vivid and light it is, and the letter's color.

### Groups

The platform (or other) groups when the list is grouped.

- `header_text`, `header_hover_text`, `header_font_size`, `header_uppercase`: the group headers.
- `show_counts`: show the number of games beside each header.
- `group_gap`: extra space above each header after the first.
- `fold_duration`: how long a group as tall as the list takes to fold or unfold (smaller groups are quicker). 0 = at once.
- `change_slide`: how far a row slides in when a game is added and out when one is removed. 0 = it only fades.

### Sort and counts

- `show_sort_value`, `sort_value_color`, `sort_value_font_size`: when sorted by last played or play time, show that value at the right of each row.
- `show_filtered_count`, `filtered_count_position`, `filtered_count_color`: the line saying how many games Installed only leaves out, with a button to show them: whether it shows, whether it sits right after the last game or at the bottom, and its color.

### Scroll and selection bars

- `scrollbar_handle`, `scrollbar_handle_hover`: the handle of the scroll bars over the list and the sidebars (the second set of scroll bar colors; the first is in Controls).
- `selection_bar_background`, `selection_bar_text`: the bar under the list that says how many games are selected. The collection banner follows it.

## Grid view (`[grid]`)

The wall of covers, with the selected game's logo, Launch button and facts in a side panel.

### Covers

- `gap`, `margin`: the space between covers, and between the covers and the edges of the area.
- `radius`: the covers' roundness.
- `min_cover_width`, `max_cover_width`: the smallest and largest the size slider makes a cover.
- `edge_fade`, `edge_fade_top`: the fade where covers leave at the bottom while scrolling, and whether the top fades too.
- `title_size`: the title under each cover, when Settings shows titles there.

### Groups

The headers above each group when the grid has a Group by. Each follows the list's setting of the same name (`[list]`) until you set it here.

- `header_height`: the height of a header's line.
- `group_gap`: extra space above each header after the first.
- `header_text`, `header_hover_text`, `header_font_size`, `header_uppercase`: the header's text.
- `show_counts`: show the number of games beside each header.

### Selection and hover

- `ring_color`, `ring_width`, `ring_gap`: the ring around the current game's cover, and the gap between ring and cover.
- `selected_opacity`: how strongly that ring shows on the other selected covers, and on the other copies of the current game when it is in several groups.
- `hover_overlay`, `hover_overlay_end`, `hover_gradient_direction`: the wash over the cover under the mouse.
- `hover_zoom`: how far the cover's picture grows under the mouse. 1 = no zoom.

### Badges

What's drawn on top of a cover.

- `badge_size`, `badge_background`, `badge_icon_color`, `badge_margin`: the round badges at the top right (favorite, update, running): size, background, icon and distance from the edges.
- `play_button`: a round Play button on the cover under the mouse that launches at once: `off`, `center` or `corner`.
- `play_button_size`, `play_button_margin`: its size, and its distance from the right and bottom edges in the corner.
- `play_button_background`, `play_button_background_end`, `play_button_icon_color`: its colors. Follows the Launch button.
- `play_button_label`, `play_button_font_size`: text beside its icon, which turns it into a pill. Empty = icon only.
- `platform_icon`, `platform_icon_size`, `platform_icon_margin`: the platform's icon at the top left: `off`, on `hover`, or `always`, its size and its distance from the edges.

### Cover pills

The small labels over a cover: a pill at the bottom center and a New badge at the top center. Grid view shows the pill when sorted by date added, last played or play time, and the New badge when sorted by date added (on games added within the days set in Settings → Library and with no play time yet). Continue playing on the Library overview follows these until it sets its own.

- `date_pill_background`, `date_pill_text`, `date_pill_font_size`: the date pill's colors and text size.
- `date_pill_radius`, `date_pill_padding_x`, `date_pill_padding_y`, `date_pill_inset`: its corners, the space around its text and its distance from the cover's bottom edge.
- `date_pill_overlap`: how much of the pill hangs below the cover, from 0 (all on the cover) to 1 (all below); 0.5 centers it on the edge. With titles under the covers it stays on the cover.
- `new_badge_background`, `new_badge_text`, `new_badge_font_size`, `new_badge_radius`: the New badge's colors, text size and corners.
- `new_badge_padding_x`, `new_badge_padding_y`: the space around the badge's text.
- `new_badge_overlap`: how much of the badge sticks out above the cover, from 0 (all on the cover) to 1 (all above).
- `new_badge_uppercase`, `new_badge_letter_spacing`: whether the badge is written in capitals, and the space between its letters.
- `pill_shadow_color`, `pill_shadow_size`: the shadow the pill and the badge cast onto the cover; a transparent color or 0 size turns it off.

### Side panel

- `panel_width`: the side panel's width. Wider panels fit the chips in three columns.
- `panel_margin`, `panel_padding`, `panel_spacing`: the space around it, inside it, and between its parts.
- `panel_background`, `panel_border`, `panel_border_width`, `panel_radius`: the panel itself. Transparent background lets the backdrop through.
- `panel_edge_fade`: the fade where its content leaves while scrolling.
- `panel_logo_height`: the tallest the game's logo gets.
- `panel_logo_min_height`: a height always kept for the logo so the Launch button doesn't jump between games. 0 = follow the logo.
- `panel_logo_top_gap`, `panel_logo_gap`: extra space above the logo, and the space between it and the Launch button.
- `panel_buttons_gap`: extra space under the Properties and More buttons.
- `card_opacity`: how solid the panel's cards are (chips, info, Friends, Achievements). 0 lets the backdrop through.
- `card_background`, `card_background_end`, `card_border`, `card_border_width`: those cards' look, in the side panel only. Follows the game page's info panel.

### Backdrop in Grid view

Grid view's own blurred backdrop; it reaches further and is a little stronger than List view's.

- `backdrop_enabled`: show it.
- `backdrop_height`, `backdrop_fade_start`: how far down it reaches and where it starts fading.
- `backdrop_opacity`, `backdrop_blur`, `backdrop_saturation`: its strength, blur and color. Blur and saturation follow `[backdrop]` until set.
- `backdrop_light_limit`: how bright light art may get, as `light_limit` in `[backdrop]`, which it follows until set.

### Side panel Launch button

Follows the game page's Launch button until you set these.

- `launch_label`: its label while it launches the game. Empty = the Launch button's label.
- `launch_height`, `launch_radius`, `launch_border`, `launch_border_width`: its size, roundness and outline.
- `launch_background`, `launch_background_end`, `launch_text`: its colors while it launches. Install, update and running keep the Launch button's colors.
- `launch_font_size`, `launch_bold`: its label's size and weight.

### Side panel Properties and More buttons

- `show_buttons`: show Properties and More under Launch. Off, Properties becomes a text button opposite Open game page, and the game menu stays on right-click.
- `properties_label`, `more_label`: their labels (More is "Actions" by default).
- `button_height`, `button_radius`, `button_border`, `button_border_width`: their size, roundness and outline.
- `button_background`, `button_text`, `button_font_size`: their fill and label.

### Side panel chips

The play time, last played and other facts.

- `chip_style`: `strip` puts them in one card split by thin lines, value first; `cards` gives each its own card; `bare` shows them without a card.
- `chip_background`, `chip_border`, `chip_border_width`: the card behind them in strip or cards style.
- `strip_value_font_size`, `strip_value_color`: the value (491.1 hours).
- `strip_label_font_size`, `strip_label_color`, `strip_uppercase_labels`: the label under it (Play time).
- `strip_hover_value_color`, `strip_hover_label_color`: both under the mouse, on a chip that opens something.
- `strip_icons`, `strip_icon_size`: the chips' icons.
- `strip_padding`: the space inside each chip. Smaller lets three fit in a row sooner.
- `strip_divider`, `strip_divider_width`: the lines between chips.

### Size slider

- `slider_width`: the length of the cover size slider at the bottom.
- `pill_button_size`: the − and + buttons beside it; also sets the height of that pill and of the selection bar.

## Banners right of the toolbar (`[notice]`)

The banners are hidden for now; the [notification center](notifications.md) lists the same notices.

Lasting notices beside the toolbar: a read-only library and Steam or Heroic changes waiting, the same two the [notification center](notifications.md) lists under Needs you (what an Import moved aside is in the center, not here). Green ones tell you something happened; yellow ones mean something is blocked until you act; gray ones show a state you chose.

### Look

- `background`, `background_end`, `gradient_direction`: the color under the tint.
- `tint_opacity`: how strongly the tint colors that background.
- `tint`, `border`, `text`, `icon`, `action_text`: a green (information) notice: its tint, outline, message, icon and text buttons (Show).
- `warning_tint`, `warning_border`, `warning_text`, `warning_icon`, `warning_action_text`: the same for a yellow (warning) notice (Show, Close Steam, Close Heroic).
- `neutral_tint`, `neutral_border`, `neutral_text`, `neutral_icon`, `neutral_action_text`, `neutral_chip`: the same for a gray (neutral) notice, which shows a state you chose, like a skipped update (Unskip). Its border, icon and chip follow the tint.
- `danger_text`: a button that removes something (Delete), in any kind.
- `border_width`, `radius`, `padding`: the outline's thickness, roundness and inner space.
- `icon_size`: the notice's icon.
- `button_height`: the height of its buttons.
- `chip`, `chip_opacity`, `chip_text`, `chip_padding`: the pill behind a file name in a message.

### Stacking

With more than one, they stack, the most urgent in front.

- `peek_count`: how many edges of the notices behind show (0–4).
- `peek_offset`, `peek_scale`, `peek_opacity`: how much lower, smaller and fainter each one behind is.
- `count`, `warning_count`, `count_opacity`: the pill with the number of notices on the front one.
- `count_text`, `count_size`: the number itself.
- `fan_close_delay`, `fan_stagger`: hovering fans the stack out. How long it waits after the pointer leaves before folding back, and how long each waits for the one in front.
- `enter_offset`: how far above its place a new notice starts.
- `leave_offset`, `dismiss_duration`: how far a dismissed notice rises as it fades, and how long it takes.

## Short messages at the bottom (`[toast]`)

The messages that pop up briefly at the bottom of the window ("Copied", "Install Azahar to play…").

They stack: the newest is in front, and older ones peek out behind it. Point at the stack to fan it out and read each one or use its link; it folds again shortly after the pointer leaves. A message doesn't time out while you point at the stack or while the window isn't the active one, so one that arrives while you play is still there when you come back. The same message twice shows once. The Settings window and the dialogs that show messages (Problems, Play history) stack them the same way.

To be rid of one before its time, point at it and press the ✕ on its corner, or drag it down or to either side and let go. Dragged only a little, it springs back.

A message is as wide as its words, icon and link need, up to `width`, so a short one is a small chip; with several showing they all take the front one's width, or the widest when the stack is fanned out. Some messages end with a link to what comes next (**Open folder** after a backup, **Play** after an Epic install, **Open log** after a game closes right away, **Properties**, **Settings**, **Show**). A failure whose explanation doesn't fit on one line says in a few words what failed ("Couldn't launch Hades"), with **Show**: it opens the whole explanation, with a button for what fixes it where there is one ("Emulators", "Properties"). Messages don't time out while it is open.

A message about a failure has an alert icon, one about a job still running (looking up new games, checking for updates) has a spinner and stays until the job ends, and its result then takes its place with a check mark. Each change keeps its own **Undo**, so you can undo recent ones in any order. If something has changed the same thing since, nothing is put back and a message says why. Undo runs out about a minute after the change, and only the last ten library changes are kept; the message then keeps its text and loses the link.

- `background`, `background_end`, `gradient_direction`: the toast's fill.
- `border`, `border_width`, `radius`: its outline and roundness.
- `text`: its message.
- `link`, `link_hover`: a link after the message ("Emulators"), and under the mouse.
- `duration`: how many milliseconds it stays. A message with a link to act on (**Undo**, "Emulators") stays at least 15 seconds, however short you set this.

For the stack:

- `position`: where along the bottom edge messages show: the middle (to start with), the left (beside the rail, while it shows) or the right.
- `width`: the widest a message gets; narrower when its words are shorter or the window is.
- `close_button`, `close_size`, `close_icon_size`, `close_hover_background`: the ✕ on the corner of the message under the pointer (on to start with), its size, the size of its cross, and its fill under the pointer. Its other colors are the message's `background`, `border` and `text`.
- `swipe_threshold`: how many pixels a message has to be dragged to be dismissed.
- `visible_count`: how many messages of a folded stack show, 1 to 5; older ones wait out of sight, a small "+2" pill on the back message says how many, and their time doesn't run until they show. When the stack fans out, every message shows; if they don't fit the window, scroll the column with the wheel or click the "+N more" pill at its top.
- `more_background`, `more_text`, `more_radius`: that pill's fill, text and corner radius; its outline is the message's `border`.
- `header_text`: the color of "5 messages" in the header above a fanned-out stack; its **Clear all** takes the message's `text` and `link_hover` colors.
- `peek_offset`, `peek_scale`: how much higher and smaller each one behind the front one is.
- `shadow_color`, `shadow_size`: the soft shadow under every message (0 = none).
- `gap`: the space between messages when fanned out.
- `fan_close_delay`, `fan_stagger`: how long the stack waits after the pointer leaves before folding, and how long each message waits for the one in front as they fan out.
- `leave_offset`: how far a message drops as it fades out.
- `icon_size`: the size of the icon before a message.
- `info_icon`, `success_icon`, `error_icon`, `loading_icon`: the icon's color for a plain message, a finished job, a failure and a running job.
- `rich_colors`, `tint_opacity`: tints success and error messages with their icon's color (off to start with), and how strongly.
