//	FileSelector - A file select dialog for Dear ImGui.
//	Copyright (c) 2026-2027 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


//
//	Include files
//

#if _WIN32
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <locale>
#include <regex>
#include <sstream>
#include <unordered_map>

#include "FileSelector.h"


//
//	FileSelector::FileSelector
//

FileSelector::FileSelector() {
	// set current path to current working directory
	nextPath = std::filesystem::current_path();

	// add default sidebar links
	addDefaultFavorites();
	addDefaultClouds();
	addDefaultLocations();
	addDefaultMedia();
}


//
//	FileSelector::SetUserFilter
//

void FileSelector::SetUserFilter(const std::string& filter) {
	std::copy_n(
		filter.c_str(),
		std::min(filter.size() + 1, sizeof(state.userFilter.InputBuf)),
		state.userFilter.InputBuf);

	state.userFilter.Build();
}


//
//	FileSelector::GetUserFilter
//

std::string FileSelector::GetUserFilter() const {
	return std::string(state.userFilter.InputBuf);
}


//
//	FileSelector::SetExtensionFilter
//

void FileSelector::SetExtensionFilter(const std::string& filter) {
	// set new filter based on file extensions (empty filter means no filtering)
	state.extensionFilter.clear();
	std::stringstream ss(filter);
	std::string extension;

	while (std::getline(ss, extension, ',')) {
		state.extensionFilter.emplace_back(extension);
	}
}


//
//	FileSelector::GetExtensionFilter
//

std::string FileSelector::GetExtensionFilter() const {
	std::string filter;
	bool first = true;

	for (auto& extension : state.extensionFilter) {
		if (first) {
			first = false;

		} else {
			filter.append(",");
		}

		filter.append(extension);
	}

	return filter;
}


//
//	FileSelector::OpenFile
//

bool FileSelector::OpenFile(std::function<void()> av, float avHeight) {
	return openDialog(Mode::openFile, std::move(av), avHeight);
}


//
//	FileSelector::SaveAs
//

bool FileSelector::SaveAs(const std::filesystem::path& defaultPath, std::function<void()> av, float avHeight) {
	if (mode == Mode::idle) {
		if (!defaultPath.empty()) {
			if (std::filesystem::is_directory(defaultPath)) {
				nextPath = defaultPath;
				saveAsString.clear();

			} else {
				const auto parentPath = defaultPath.parent_path();

				if (!parentPath.empty()) {
					nextPath = parentPath;
				}

				saveAsString = pathToString(defaultPath.filename());
			}

		} else {
			saveAsString.clear();
		}
	}

	return openDialog(Mode::saveAs, std::move(av), avHeight);
}


//
//	FileSelector::SelectFiles
//

bool FileSelector::SelectFiles(std::function<void()> av, float avHeight) {
	return openDialog(Mode::selectFiles, std::move(av), avHeight);
}


//
//	FileSelector::SelectDirectory
//

bool FileSelector::SelectDirectory(std::function<void()> av, float avHeight) {
	return openDialog(Mode::selectDirectory, std::move(av), avHeight);
}


//
//	FileSelector::Close
//

void FileSelector::Close() {
	if (mode != Mode::idle) {
		mode = Mode::idle;
		action = Action::cancelled;
	}
}


//
//	FileSelector::openDialog
//

bool FileSelector::openDialog(Mode openMode, std::function<void()> av, float avHeight) {
	// don't open multiple instances
	if (mode == Mode::idle) {
		mode = openMode;
		accessoryView = std::move(av);
		accessoryViewHeight = avHeight;
		selectedPath.clear();
		selectedPaths.clear();
		refreshListings = true;
		requestOpen = true;
		return true;

	} else {
		return false;
	}
}


//
//	FileSelector::SetSelectedExtension
//

void FileSelector::SetSelectedExtension(const std::filesystem::path& extension) {
	if (mode == Mode::saveAs && saveAsString.size()) {
		selectedPath.replace_extension(extension);
		saveAsString = pathToString(stringToPath(saveAsString).replace_extension(extension));
	}
}


//
//	FileSelector::Render
//

bool FileSelector::Render() {
	// don't do anything if a file selector isn't open
	if (mode == Mode::idle) {
		return false;
	}

	// ask popup to be opened (if required)
	if (requestOpen) {
		ImGui::OpenPopup("ImGuiFileSelector");
		requestOpen = false;
	}

	// render the selector popup
	auto viewPort = ImGui::GetMainViewport();
	const ImVec2 center = viewPort->GetCenter();
	const ImVec2 maxSize = viewPort->Size;
	const ImVec2 minSize = maxSize * 0.7f;
	ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSizeConstraints(minSize, maxSize);

	const ImGuiWindowFlags windowFlags =
		ImGuiWindowFlags_NoTitleBar |
		ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoScrollbar;

	if (ImGui::BeginPopupModal("###ImGuiFileSelector", nullptr, windowFlags)) {
		// render dialog window and possible popups
		action = Action::none;
		renderFileDialog();
		renderPopups();

		if (ImGui::Shortcut(ImGuiKey_Escape)) {
			selectedPath.clear();
			selectedPaths.clear();
			action = Action::cancelled;
		}

		// see if user made selection
		if (action != Action::none && action != Action::cancelled) {
			// remove recent places entry to avoid duplication (if required)
			const auto i = std::find(state.recentPlaces.begin(), state.recentPlaces.end(), state.currentPath);

			if (i != state.recentPlaces.end()) {
				state.recentPlaces.erase(i);
			}

			// limit list (if required)
			if (state.recentPlaces.size() > 7) {
				state.recentPlaces.resize(7);
			}

			// add current path to recent places
			state.recentPlaces.emplace(state.recentPlaces.begin(), state.currentPath);
		}

		if (action != Action::none) {
			// close selector popup
			ImGui::CloseCurrentPopup();
			mode = Mode::idle;
		}

		ImGui::EndPopup();
	}

	return action != Action::none;
}


//
//	FileSelector::SetState
//

void FileSelector::SetState(const State& newState) {
	if (std::filesystem::exists(newState.currentPath)) {
		state.currentPath = newState.currentPath;
	}

	state.recentPlaces.clear();

	for (auto& path : newState.recentPlaces) {
		if (std::filesystem::exists(path)) {
			state.recentPlaces.emplace_back(path);
		}
	}

	state.view = newState.view;
	state.showSideBar = newState.showSideBar;
	state.showHidden = newState.showHidden;
	state.extensionFilter = newState.extensionFilter;
	state.userFilter = newState.userFilter;
	state.sortColumn = newState.sortColumn;
	state.sortOrder = newState.sortOrder;
	state.sizeBarWidthInGlyphs = newState.sizeBarWidthInGlyphs;
}


//
//	FileSelector::SetLabels
//

void FileSelector::SetLabels(Labels& newLabels) {
	labels = newLabels;
	refreshListings = true;
}


//
//	FileSelector::setCurrentPath
//

bool FileSelector::setCurrentPath(const std::filesystem::path& path, bool addHistory) {
	// convert path to an absolute, unique path with no relative elements (. or ..) or symbolic links
	std::error_code ec;
	const auto canonicalPath = std::filesystem::canonical(path, ec);

	// sanity checks
	if (ec) {
		return false;
	}

	if (!isAccessible(canonicalPath)) {
		return false;
	}

	// ignore request if we already are looking at this place
	if (path == state.currentPath) {
		return false;
	}

	// save new path
	state.currentPath = canonicalPath;

	// reset selections
	selectedPath.clear();
	selectedPaths.clear();

	// build a stack of path parts (in reverse order)
	pathStack.clear();
	std::filesystem::path partialPath;

	for (auto i = state.currentPath.begin(); i != state.currentPath.end(); i++) {
		partialPath /= *i;
		pathStack.emplace_back(pathToString(*i), partialPath);
	}

#ifdef _WIN32
	// handle root name/directory/path madness in Windows (thank you DOS :-)
	pathStack[1].name = pathToString(pathStack[1].path);
	pathStack.erase(pathStack.begin());
#endif

	std::reverse(pathStack.begin(), pathStack.end());

	// add to history (if required)
	if (addHistory) {
		pathHistory.resize(historyIndex);
		pathHistory.emplace_back(canonicalPath);
		historyIndex++;
	}

	refreshListings = true;
	return true;
}


//
//	FileSelector::setView
//

void FileSelector::setView(View view) {
	if (state.view != view) {
		if (state.view == View::columns || view == View::columns) {
			refreshListings = true;
		}

		state.view = view;
	}
}


//
//	FileSelector::renderFileDialog
//

void FileSelector::renderFileDialog() {
	// update path (if required)
	if (!nextPath.empty()) {
		setCurrentPath(nextPath, true);
		nextPath.clear();
	}

	// refresh directory lists (if required)
	if (refreshListings) {
		updateListings();
		refreshListings = false;
	}

	// select item (if required)
	if (!nextSelection.empty()) {
		selectEntry(nextSelection);
		nextSelection.clear();
	}

	// get reusable values
	frameHeight = ImGui::GetFrameHeight();
	glyphSize = ImGui::CalcTextSize("#");
	itemSpacing = ImGui::GetStyle().ItemSpacing;
	extraSpacing = frameHeight * 0.4f;

	// generate sidebar (if configured)
	if (state.showSideBar) {
		const auto availableSpace = ImGui::GetContentRegionAvail();

		const ImGuiChildFlags flags =
			ImGuiChildFlags_Borders |
			ImGuiChildFlags_ResizeX;

		if (ImGui::BeginChild("sideBar",ImVec2(glyphSize.x * state.sizeBarWidthInGlyphs, availableSpace.y), flags)) {
			renderSideBar();
		}

		ImGui::EndChild();
		ImGui::SameLine();
	}

	// render main area
	if (ImGui::BeginChild("mainArea", ImGui::GetContentRegionAvail())) {
		renderHeader();
		const auto availableSpace = ImGui::GetContentRegionAvail();
		const auto accessorHeight = accessoryView ? 1.0f + accessoryViewHeight + extraSpacing * 2.0f + itemSpacing.y * 2.0f : 0.0f;
		const auto actionButtonHeight = frameHeight * 1.5f + itemSpacing.y * 2.0f;
		const auto size = ImVec2(availableSpace.x, availableSpace.y - actionButtonHeight - accessorHeight);

		switch (state.view) {
			case View::icons: renderIconView(size); break;
			case View::list: renderListView(size); break;
			case View::columns: renderColumnView(size); break;
		}

		if (accessoryView) {
			spacing();
			accessoryView();
			spacing();
			ImGui::Separator();
		}

		renderActionButtons();
	}

	ImGui::EndChild();
}


//
//	FileSelector::renderSideBar
//

void FileSelector::renderSideBar() {
	// render sidebar group (empty groups are skipped)
	renderSideBarGroup(labels.favorites.c_str(), favorites);
	renderSideBarGroup(labels.clouds.c_str(), clouds);
	renderSideBarGroup(labels.locations.c_str(), locations);
	renderSideBarGroup(labels.media.c_str(), media);
}


//
//	FileSelector::renderSideBarGroup
//

void FileSelector::renderSideBarGroup(const std::string& label, SideBarGroup& group) {
	// skip empty groups
	if (group.entries.size()) {
		// render group label and expansion toggle
		grouping(label.c_str(), &(group.expanded));

		// ensure group content is visible
		if (group.expanded) {
			ImGui::Indent();

			// render all group entries
			for (auto& entry : group.entries) {
				ImGui::PushID(&entry);

				if (ImGui::Selectable(entry.name.c_str())) {
					// select path if group entry is selected
					nextPath = entry.path;
				}

				ImGui::PopID();
			}

			ImGui::Unindent();
		}

		ImGui::Spacing();
	}
}


//
//	FileSelector::renderHeader
//

void FileSelector::renderHeader() {
	// render header part of common area
	const auto width = ImGui::GetContentRegionAvail().x;
	spacing();

	// render filename input if we are in "SaveAs" mode
	if (mode == Mode::saveAs) {
		const auto saveAsPos = ImGui::GetCursorScreenPos();
		const auto saveAsWidth = glyphSize.x * 30.0f;
		const auto totalWidth = ImGui::CalcTextSize(labels.saveAs.c_str()).x + itemSpacing.x + saveAsWidth;
		ImGui::SetCursorScreenPos(ImVec2(saveAsPos.x + (width - totalWidth) * 0.5f, saveAsPos.y));
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(labels.saveAs.c_str());
		ImGui::SameLine();
		ImGui::SetNextItemWidth(saveAsWidth);

		if (ImGui::IsWindowAppearing()) {
			ImGui::SetKeyboardFocusHere();
		}

		if (inputPath("###saveas", &saveAsString)) {
			virtualOK = true;
		}

		spacing();
	}

	// render history navigation buttons
	auto disabled = historyIndex <= 1;
	if (disabled) { ImGui::BeginDisabled(); }

	if (ImGui::ArrowButton("previous", ImGuiDir_Left)) {
		historyIndex--;
		setCurrentPath(pathHistory[historyIndex - 1], false);
	}

	if (disabled) { ImGui::EndDisabled(); }

	ImGui::SameLine();
	disabled = historyIndex == pathHistory.size();
	if (disabled) { ImGui::BeginDisabled(); }

	if (ImGui::ArrowButton("next", ImGuiDir_Right)) {
		setCurrentPath(pathHistory[historyIndex++], false);
	}

	if (disabled) { ImGui::EndDisabled(); }
	ImGui::SameLine();

	// render view selector
	ImGui::SetNextItemWidth(glyphSize.x * 6.0f);

	if (ImGui::BeginCombo("##view", nullptr)) {
		ImGui::MenuItem(labels.showSideBar.c_str(), nullptr, &state.showSideBar);
		ImGui::MenuItem(labels.showHidden.c_str(), nullptr, &state.showHidden);
		ImGui::Separator();
		ImGui::TextDisabled("%s", labels.showItemsAs.c_str());
		bool selected;
		selected = state.view == View::icons; if (ImGui::MenuItem(labels.icons.c_str(), nullptr, selected)) { setView(View::icons); }
		selected = state.view == View::list; if (ImGui::MenuItem(labels.list.c_str(), nullptr, selected)) { setView(View::list); }
		selected = state.view == View::columns; if (ImGui::MenuItem(labels.columns.c_str(), nullptr, selected)) { setView(View::columns); }
		ImGui::EndCombo();
	}

	if (ImGui::BeginComboPreview()) {
		const auto drawList = ImGui::GetWindowDrawList();
		const auto pos = ImGui::GetCursorScreenPos();
		const auto color = ImGui::GetColorU32(ImGuiCol_TextDisabled);

		switch (state.view) {
			case View::icons: {
				const auto rectangle = [drawList, color](ImVec2 p, ImVec2 s) {
					drawList->AddRect(p, p + s, color);
				};

				const auto gap = 1.0f;
				const auto side = (glyphSize.y - gap) * 0.5f;
				const auto size = ImVec2(side, side);
				rectangle(pos, size);
				rectangle(pos + ImVec2(side + gap, 0.0f), size);
				rectangle(pos + ImVec2(0.0f, side + gap), size);
				rectangle(pos + ImVec2(side + gap, side + gap), size);
				break;
			}

			case View::list: {
				const auto line = [drawList, color](ImVec2 p, float w) {
					drawList->AddCircle(p + ImVec2(1.0f, 0.0f), 1.0f, color);
					drawList->AddLineH(p.x + 3.0f, p.x + w, p.y, color);
				};

				const auto iconWidth = glyphSize.y;
				line(pos + ImVec2(0.0f, 2.0f), iconWidth);
				line(pos + ImVec2(0.0f, glyphSize.y * 0.5f), iconWidth);
				line(pos + ImVec2(0.0f, glyphSize.y - 2.0f), iconWidth);
				break;
			}

			case View::columns: {
				const auto rectangle = [drawList, color](ImVec2 p, ImVec2 s) {
					drawList->AddRect(p, p + s, color);
				};

				const auto columnWidth = glyphSize.y / 3.0f;
				const auto size = ImVec2(columnWidth, glyphSize.y);
				rectangle(pos, size);
				rectangle(pos + ImVec2(columnWidth, 0.0f), size);
				rectangle(pos + ImVec2(columnWidth * 2.0f, 0.0f), size);
				break;
			}
		}

		ImGui::EndComboPreview();
	}

	// render path selector and recent places
	ImGui::SameLine();
	const auto pathSelectorWidth = glyphSize.x * 25.0f;
	const auto filterWidth = glyphSize.x * 20.0f;
	const auto selectorFilterGap = (ImGui::GetContentRegionAvail().x - pathSelectorWidth - filterWidth) * 0.5f;
	ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(selectorFilterGap, 0.0f));

	const float itemHeight = ImGui::GetTextLineHeightWithSpacing();
	const float popupHeight = itemHeight * 12 + ImGui::GetStyle().FramePadding.y * 4.0f;
	ImGui::SetNextWindowSizeConstraints(ImVec2(0, 0), ImVec2(FLT_MAX, popupHeight));
	ImGui::SetNextItemWidth(pathSelectorWidth);

	if (ImGui::BeginCombo("###pathSelector", pathStack[0].name.c_str())) {
		for (auto i = pathStack.begin() + 1; i < pathStack.end(); i++) {
			ImGui::PushID(&(*i));

			if (ImGui::Selectable(i->name.c_str())) {
				nextPath = i->path;
			}

			ImGui::PopID();
		}

		ImGui::Separator();
		ImGui::TextDisabled("%s", labels.recentPlaces.c_str());

		for (auto i = state.recentPlaces.begin(); i < state.recentPlaces.end(); i++) {
			ImGui::PushID(&(*i));
			const auto name = pathToString(i->filename());

			if (ImGui::Selectable(reinterpret_cast<const char*>(name.c_str()))) {
				nextPath = *i;
			}

			ImGui::PopID();
		}

		ImGui::EndCombo();
	}

	// render user filter input field
	ImGui::SameLine();
	ImGui::SetCursorScreenPos(ImGui::GetCursorScreenPos() + ImVec2(selectorFilterGap, 0.0f));
	ImGui::SetNextItemWidth(filterWidth);

	if (inputStringWithHint("###filter", labels.filter.c_str(), &filterString)) {
		SetUserFilter(filterString);
	}

	spacing();
}


//
//	FileSelector::renderIconView
//

void FileSelector::renderIconView(ImVec2 size) {
	ImGui::BeginChild("iconView", size, ImGuiChildFlags_Borders);

	auto drawList = ImGui::GetWindowDrawList();
	auto font = ImGui::GetFont();
	const auto color = ImGui::GetColorU32(ImGuiCol_Text);

	const auto fontSize = ImGui::GetStyle().FontSizeBase - 2.0f;
	const auto iconMargin = glyphSize.x * 4.0f;
	const auto iconOffset = ImVec2(iconMargin, itemSpacing.y);
	const auto iconSize = glyphSize.y * state.iconScale;
	const auto right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;

	listing.forEach(state, [&](Entry& entry) {
		const auto pos = ImGui::GetCursorScreenPos();
		const auto label = entry.nameString.c_str();
		const auto labelSize = font->CalcTextSizeA(fontSize, FLT_MAX, iconSize + iconMargin * 2.0f, label);
		const auto entrySize = ImVec2(iconSize + iconMargin * 2.0f, itemSpacing.y + iconSize + labelSize.y);

		if (ImGui::InvisibleButton(("##" + entry.nameString).c_str(), entrySize)) {
			handleEntrySelection(entry);
		}

		if (ImGui::IsItemHovered()) {
			if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
				handleEntrySelection(entry);
			}

			if (ImGui::IsItemActive()) {
				drawList->AddRectFilled(pos, pos + entrySize, ImGui::GetColorU32(ImGuiCol_HeaderActive));

			} else {
				drawList->AddRectFilled(pos, pos + entrySize, ImGui::GetColorU32(ImGuiCol_HeaderHovered));
			}

		} else if (entry.isSelected) {
			drawList->AddRectFilled(pos, pos + entrySize, ImGui::GetColorU32(ImGuiCol_Header));
		}

		// render popup context menu for right click (ctrl-click on MacOS)
		renderEntryContextMenu(entry);

		// render the icon
		const IconData iconData{
			pos + iconOffset,
			state.iconScale,
			ImVec2(iconSize, iconSize),
			drawList,
			entry.isDirectory,
			entry.extension
		};

		renderIcon(iconData);

		// render the label
		const auto labelPos = ImVec2(pos.x + (entrySize.x - labelSize.x) / 2.0f, pos.y + itemSpacing.y + iconSize);
		drawList->AddText(font, fontSize, labelPos, color, label, 0, entrySize.x);

		if (pos.x + entrySize.x * 2.0f < right) {
			ImGui::SameLine();
		}
	});

	renderListingContextMenu();
	ImGui::EndChild();
}


//
//	FileSelector::renderListView
//

void FileSelector::renderListView(ImVec2 size) {
	// build table of current directory entries
	const ImGuiTableFlags tableFlags =
		ImGuiTableFlags_ScrollY |
		ImGuiTableFlags_RowBg |
		ImGuiTableFlags_BordersOuterH |
		ImGuiTableFlags_Sortable;

	if (ImGui::BeginTable("listView", 4, tableFlags, size)) {
		ImGui::TableSetupColumn(labels.nameColumn.c_str(), ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn(labels.typeColumn.c_str(), ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoResize);
		ImGui::TableSetupColumn(labels.dateColumn.c_str(), ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoResize);
		ImGui::TableSetupColumn(labels.sizeColumn.c_str(), ImGuiTableColumnFlags_WidthFixed | ImGuiTableColumnFlags_NoResize);
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableHeadersRow();

		// handle sort requests
		if (ImGuiTableSortSpecs* sortSpecs = ImGui::TableGetSortSpecs()) {
			if (sortSpecs->SpecsDirty) {
				sortSpecs->SpecsDirty = false;
				state.sortColumn = static_cast<SortColumn>(sortSpecs->Specs->ColumnIndex);
				state.sortOrder	= sortSpecs->Specs->SortDirection == ImGuiSortDirection_Ascending ? SortOrder::ascending : SortOrder::descending;
				listing.sort(state);
			}
		}

		// render each entry
		listing.forEach(state, [this](Entry& entry) {
			ImGui::TableNextRow();

			// show filename
			ImGui::TableSetColumnIndex(0);

			// render the icon
			auto drawList = ImGui::GetWindowDrawList();
			const auto iconSize = ImVec2(glyphSize.y, glyphSize.y);

			const IconData iconData{
				ImGui::GetCursorScreenPos(),
				1.0f,
				iconSize,
				drawList,
				entry.isDirectory,
				entry.extension
			};

			renderIcon(iconData);
			ImGui::Dummy(iconSize);
			ImGui::SameLine();

			constexpr ImGuiSelectableFlags selectableFlags =
				ImGuiSelectableFlags_SpanAllColumns |
				ImGuiSelectableFlags_AllowDoubleClick;

			if (ImGui::Selectable(entry.nameString.c_str(), entry.isSelected, selectableFlags)) {
				handleEntrySelection(entry);
			}

			// render popup context menu for right click (ctrl-click on MacOS)
			renderEntryContextMenu(entry);

			// show type
			ImGui::TableSetColumnIndex(1);
			ImGui::TextUnformatted(entry.typeString.c_str());

			// show date
			ImGui::TableSetColumnIndex(2);
			ImGui::TextUnformatted(entry.dateString.c_str());

			// show size
			ImGui::TableSetColumnIndex(3);
			ImGui::TextUnformatted(entry.sizeString.c_str());
		});

		ImGui::EndTable();
	}
}


//
//	FileSelector::renderColumnView
//

void FileSelector::renderColumnView(ImVec2 size) {
	ImGui::BeginChild(
		"columnView",
		size,
		ImGuiChildFlags_AlwaysUseWindowPadding,
		ImGuiWindowFlags_AlwaysHorizontalScrollbar);

	const auto availableSpace = ImGui::GetContentRegionAvail();
	const auto columnSize = ImVec2(state.columnWidthInGlyphs * glyphSize.x, availableSpace.y);
	const auto iconSize = ImVec2(glyphSize.y, glyphSize.y);
	auto first = true;

	// render the "parent" columns
	for (auto& column : columns) {
		if (first) {
			first = false;

		} else {
			ImGui::SameLine();
		}

		ImGui::BeginChild(pathToString(column.getPath()).c_str(), columnSize, ImGuiChildFlags_Borders);

		column.forEach(state, [&](NamedPath& entry) {
			// render the icon
			const IconData iconData{
				ImGui::GetCursorScreenPos(),
				1.0f,
				iconSize,
				ImGui::GetWindowDrawList(),
				entry.isDirectory,
				entry.extension
			};

			renderIcon(iconData);
			ImGui::Dummy(iconSize);
			ImGui::SameLine();

			// render the name
			ImGui::Selectable(entry.name.c_str(), column.getSelectedChild() == entry.name);

			// handle clicks and double chicks
			const auto clickCount = ImGui::GetItemClickedCountWithSingleClickDelay(ImGuiMouseButton_Left, 0.0f);

			if (clickCount == 1) {
				if (entry.isDirectory) {
					// make this directory the current path
					nextPath = entry.path;

				} else {
					// make this column the current path
					nextPath = column.getPath();

					// and handle file action based on current mode
					if (mode == Mode::openFile || mode == Mode::saveAs) {
						nextSelection = entry.path;

						if (mode == Mode::saveAs) {
							saveAsString = entry.name;
						}
					}
				}

			} else if (clickCount == 2) {
				// handle file action based on current mode
				if (mode == Mode::openFile) {
					nextPath = column.getPath();
					selectedPath = entry.path;
					action = Action::selectedOpenFile;

				} else if (mode == Mode::saveAs) {
					nextPath = column.getPath();

					if (std::filesystem::exists(entry.path)) {
						nextSelection = entry.path;
						openOverWrite = true;

					} else {
						selectedPath = entry.path;
						action = Action::selectedSaveAs;
					}

				} else if (mode == Mode::selectDirectory && entry.isDirectory) {
					nextPath = entry.path;
					selectedPath = entry.path;
					action = Action::selectedDirectory;
				}
			}
		});

		ImGui::EndChild();
	}

	// render the current path column
	ImGui::SameLine();
	ImGui::BeginChild("current", columnSize, ImGuiChildFlags_Borders);

	listing.forEach(state, [&](Entry& entry) {
			// render the icon
			const IconData iconData{
				ImGui::GetCursorScreenPos(),
				1.0f,
				iconSize,
				ImGui::GetWindowDrawList(),
				entry.isDirectory,
				entry.extension
			};

			renderIcon(iconData);
			ImGui::Dummy(iconSize);
			ImGui::SameLine();

			// render the name
			if (ImGui::Selectable(entry.nameString.c_str(), entry.isSelected, ImGuiSelectableFlags_AllowDoubleClick)) {
				handleEntrySelection(entry);
			}

			// render popup context menu for right click (ctrl-click on MacOS)
			renderEntryContextMenu(entry);
	});

	renderListingContextMenu();
	ImGui::EndChild();

	if (scrollToRight) {
		ImGui::SetScrollHereX(1.0f);
		scrollToRight = false;
	}

	ImGui::EndChild();
}


//
//	FileSelector::renderIcon
//

void FileSelector::renderIcon(const IconData& data) {
	// run external icon renderer as first choice (if configured and willed to render this icon)
	bool useBuiltInIcons = true;

	if (iconRenderer) {
		if (iconRenderer(data)) {
			useBuiltInIcons = false;
		}
	}

	// use the internal icon rendering capabilities
	if (useBuiltInIcons) {
		if (data.isDirectory) {
			renderFolder(data.drawList, data.pos, data.scale);

		} else {
			renderFile(data.drawList, data.pos, data.scale, data.extension);
		}
	}
}


//
//	FileSelector::renderEntryContextMenu
//

void FileSelector::renderEntryContextMenu(Entry& entry) {
	if (ImGui::BeginPopupContextItem()) {
		if (ImGui::MenuItem(labels.rename.c_str())) {
			openRename = true;
			oldMoveName = entry.nameString;
		}

		if (ImGui::MenuItem(labels.moveToTrash.c_str())) {
			if (moveToTrashCan(entry.path, errorMessage)) {
				if (entry.isSelected) {
					unSelectEntry(entry);
				}

				refreshListings = true;

			} else {
				openError = true;
			}
		}

		if (ImGui::MenuItem(labels.duplicate.c_str())) {
			std::error_code ec;

			std::filesystem::copy(
				entry.path,
				getDuplicatePathName(entry.path),
				std::filesystem::copy_options::recursive,
				ec);

			if (ec) {
				errorMessage = ec.message();
				openError = true;

			} else {
				nextPath = state.currentPath;
			}
		}

		if (ImGui::MenuItem(labels.permissions.c_str())) {
			oldPermissions = std::filesystem::status(entry.path).permissions();
			newPermissions = oldPermissions;
			permissionsPath = entry.path;
			openPermissions = true;
		}

		if (ImGui::MenuItem(labels.showInFinder.c_str())) {
			showInFinder(entry.path.parent_path());
		}

		ImGui::EndPopup();
	}
}


//
//	FileSelector::renderListingContextMenu
//

void FileSelector::renderListingContextMenu() {
	if (ImGui::BeginPopupContextWindow(nullptr, ImGuiPopupFlags_NoOpenOverItems)) {
		const auto sortMenu = [this](const std::string& label, SortColumn column) {
			const bool isSelected = state.sortColumn == column;

			if (ImGui::MenuItem(label.c_str(), nullptr, isSelected)) {
				if (isSelected) {
					state.sortOrder = (state.sortOrder == SortOrder::ascending)
						? SortOrder::descending
						: SortOrder::ascending;

				} else {
					state.sortColumn = column;
					state.sortOrder = SortOrder::ascending;
				}

				listing.sort(state);
			}
		};

		if (ImGui::MenuItem(labels.showInFinder.c_str())) {
			showInFinder(state.currentPath.parent_path());
		}

		ImGui::Separator();

		ImGui::TextDisabled("%s", labels.sortItemsBy.c_str());
		sortMenu(labels.nameColumn, SortColumn::name);
		sortMenu(labels.typeColumn, SortColumn::type);
		sortMenu(labels.dateColumn, SortColumn::date);
		sortMenu(labels.sizeColumn, SortColumn::size);
		ImGui::EndPopup();
	}
}


//
//	FileSelector::renderActionButtons
//

void FileSelector::renderActionButtons() {
	// a little vertical spacing
	spacing();

	// add ability to create a new folder
	if (ImGui::Button(labels.newFolder.c_str())) {
		openNewFolder = true;
	}

	ImGui::SameLine();

	// select label for "OK" button
	const std::string& okLabel = (mode == Mode::openFile) ? labels.open : (mode == Mode::saveAs) ? labels.save : labels.select;

	// right align buttons
	const auto size = rightAlign(labels.cancel, okLabel);

	// handle cancel button and shortcut
	if (ImGui::Button(labels.cancel.c_str(), size)) {
		selectedPath.clear();
		selectedPaths.clear();
		action = Action::cancelled;
	}

	// handle OK button (disable when nothing is selected)
	ImGui::SameLine();
	const auto okAvailable = isOkAvailable();

	if (!okAvailable) {
		ImGui::BeginDisabled();
	}

	if (ImGui::Button(okLabel.c_str(), size) ||
		(okAvailable && ImGui::Shortcut(ImGuiKey_Enter, ImGuiInputFlags_RouteFromRootWindow)) ||
		virtualOK) {

		virtualOK = false;
		handleOk();
	}

	if (!okAvailable) {
		ImGui::EndDisabled();
	}
}


//
//	FileSelector::renderPopups
//

void FileSelector::renderPopups() {
	// render possible popup dialogs (these function do nothing unless triggered)
	renderOverWritePopup();
	renderNewFolderPopup();
	renderRenamePopup();
	renderPermissionsPopup();
	renderErrorPopup();
}


//
//	FileSelector::renderOverWritePopup
//

void FileSelector::renderOverWritePopup() {
	// open dialog (if required)
	if (openOverWrite) {
		ImGui::OpenPopup(labels.confirmationWindow.c_str());
		openOverWrite = false;
	}

	// render dialog (if required)
	if (ImGui::BeginPopupModal(labels.confirmationWindow.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		spacing();
		ImGui::TextUnformatted(labels.fileExists.c_str());

		spacing();
		const auto size = rightAlign(labels.cancel, labels.ok);

		if (ImGui::Button(labels.cancel.c_str(), size)) {
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();

		if (ImGui::Button(labels.ok.c_str(), size)) {
			action = Action::selectedSaveAs;
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}
}


//
//	FileSelector::renderNewFolderPopup
//

void FileSelector::renderNewFolderPopup() {
	// open dialog (if required)
	bool appearing = false;

	if (openNewFolder) {
		ImGui::OpenPopup(labels.newFolder.c_str());
		openNewFolder = false;
		newFolderName.clear();
		newFolderError.clear();
		appearing = true;
	}

	// render dialog (if required)
	if (ImGui::BeginPopupModal(labels.newFolder.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		ImGui::TextUnformatted(labels.nameOfNewFolder.c_str());

		spacing();

		if (appearing) {
			ImGui::SetKeyboardFocusHere();
		}

		inputPath("###newfolder", &newFolderName);
		const bool emptyName = newFolderName.empty();
		const bool invalidName = std::filesystem::exists(state.currentPath / newFolderName);

		if (!emptyName && invalidName) {
			ImGui::TextDisabled("%s", labels.nameTaken.c_str());
		}

		if (newFolderError.size()) {
			ImGui::TextDisabled("%s", newFolderError.c_str());
		}

		spacing();
		const auto size = rightAlign(labels.cancel, labels.create);

		if (ImGui::Button(labels.cancel.c_str(), size) || ImGui::Shortcut(ImGuiKey_Escape)) {
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();

		if (emptyName || invalidName) {
			ImGui::BeginDisabled();
		}

		if (ImGui::Button(labels.create.c_str(), size) || ImGui::Shortcut(ImGuiKey_Enter, ImGuiInputFlags_RouteOverActive)) {
			std::error_code ec;
			std::filesystem::create_directory(state.currentPath / newFolderName, ec);

			if (ec) {
				newFolderError = ec.message();

			} else {
				refreshListings = true;
				ImGui::CloseCurrentPopup();
			}
		}

		if (emptyName || invalidName) {
			ImGui::EndDisabled();
		}

		ImGui::EndPopup();
	}
}


//
//	FileSelector::renderRenamePopup
//

void FileSelector::renderRenamePopup() {
	// open dialog (if required)
	bool appearing = false;

	if (openRename) {
		ImGui::OpenPopup(labels.rename.c_str());
		openRename = false;
		newMoveName = oldMoveName;
		moveError.clear();
		appearing = true;
	}

	// render dialog (if required)
	if (ImGui::BeginPopupModal(labels.rename.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		spacing();

		if (appearing) {
			ImGui::SetKeyboardFocusHere();
		}

		inputPath("###newname", &newMoveName);
		const bool emptyName = newMoveName.empty();
		const bool invalidName = std::filesystem::exists(state.currentPath / newMoveName);

		if (!emptyName && invalidName) {
			ImGui::TextDisabled("%s", labels.nameTaken.c_str());
		}

		if (moveError.size()) {
			ImGui::TextDisabled("%s", moveError.c_str());
		}

		spacing();
		const auto size = rightAlign(labels.cancel, labels.rename);

		if (ImGui::Button(labels.cancel.c_str(), size) || ImGui::Shortcut(ImGuiKey_Escape)) {
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();

		if (emptyName || invalidName) {
			ImGui::BeginDisabled();
		}

		if (ImGui::Button(labels.rename.c_str(), size) || ImGui::Shortcut(ImGuiKey_Enter, ImGuiInputFlags_RouteOverActive)) {
			std::error_code ec;
			std::filesystem::rename(state.currentPath / oldMoveName, state.currentPath / newMoveName, ec);

			if (ec) {
				moveError = ec.message();

			} else {
				refreshListings = true;
				ImGui::CloseCurrentPopup();
			}
		}

		if (emptyName || invalidName) {
			ImGui::EndDisabled();
		}

		ImGui::EndPopup();
	}
}


//
//	FileSelector::renderPermissionsPopup
//

void FileSelector::renderPermissionsPopup() {
	// open dialog (if required)
	if (openPermissions) {
		ImGui::OpenPopup(labels.permissions.c_str());
		permissionsError.clear();
		openPermissions = false;
	}

	// render dialog (if required)
	if (ImGui::BeginPopupModal(labels.permissions.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		spacing();

		static constexpr std::filesystem::perms readAll =
			std::filesystem::perms::owner_read |
			std::filesystem::perms::group_read |
			std::filesystem::perms::others_read;

		static constexpr std::filesystem::perms writeAll =
			std::filesystem::perms::owner_write |
			std::filesystem::perms::group_write |
			std::filesystem::perms::others_write;

		static constexpr std::filesystem::perms execAll =
			std::filesystem::perms::owner_exec |
			std::filesystem::perms::group_exec |
			std::filesystem::perms::others_exec;

		if (ImGui::BeginTable("permissions", 4)) {
			ImGui::TableNextRow();
			ImGui::TableNextColumn(); permissionsButton(labels.all, std::filesystem::perms::all);
			ImGui::TableNextColumn(); permissionsButton(labels.read, readAll);
			ImGui::TableNextColumn(); permissionsButton(labels.write, writeAll);
			ImGui::TableNextColumn(); permissionsButton(labels.exec, execAll);

			ImGui::TableNextRow();
			ImGui::TableNextColumn(); permissionsButton(labels.owner, std::filesystem::perms::owner_all);
			ImGui::TableNextColumn(); permissionCheckBox("###ownerRead", std::filesystem::perms::owner_read);
			ImGui::TableNextColumn(); permissionCheckBox("###ownerWrite", std::filesystem::perms::owner_write);
			ImGui::TableNextColumn(); permissionCheckBox("###ownerExec", std::filesystem::perms::owner_exec);

			ImGui::TableNextRow();
			ImGui::TableNextColumn(); permissionsButton(labels.group, std::filesystem::perms::group_all);
			ImGui::TableNextColumn(); permissionCheckBox("###groupRead", std::filesystem::perms::group_read);
			ImGui::TableNextColumn(); permissionCheckBox("###groupWrite", std::filesystem::perms::group_write);
			ImGui::TableNextColumn(); permissionCheckBox("###groupExec", std::filesystem::perms::group_exec);

			ImGui::TableNextRow();
			ImGui::TableNextColumn(); permissionsButton(labels.others, std::filesystem::perms::others_all);
			ImGui::TableNextColumn(); permissionCheckBox("###othersRead", std::filesystem::perms::others_read);
			ImGui::TableNextColumn(); permissionCheckBox("###othersWrite", std::filesystem::perms::others_write);
			ImGui::TableNextColumn(); permissionCheckBox("###othersExec", std::filesystem::perms::others_exec);

			ImGui::EndTable();
		}

		if (permissionsError.size()) {
			ImGui::TextDisabled("%s", permissionsError.c_str());
		}

		spacing();
		const auto size = rightAlign(labels.cancel, labels.ok);

		if (ImGui::Button(labels.cancel.c_str(), size) || ImGui::Shortcut(ImGuiKey_Escape)) {
			ImGui::CloseCurrentPopup();
		}

		ImGui::SameLine();

		if (newPermissions == oldPermissions) {
			ImGui::BeginDisabled();
		}

		if (ImGui::Button(labels.ok.c_str(), size) || ImGui::Shortcut(ImGuiKey_Enter, ImGuiInputFlags_RouteOverActive)) {
			std::error_code ec;
			std::filesystem::permissions(permissionsPath, newPermissions, ec);

			if (ec) {
				permissionsError = ec.message();

			} else {
				refreshListings = true;
				ImGui::CloseCurrentPopup();
			}
		}

		if (newPermissions == oldPermissions) {
			ImGui::EndDisabled();
		}

		ImGui::EndPopup();
	}
}


//
//	FileSelector::renderErrorPopup
//

void FileSelector::renderErrorPopup() {
	// open dialog (if required)
	if (openError) {
		ImGui::OpenPopup(labels.errorWindow.c_str());
		openError = false;
	}

	// render dialog (if required)
	if (ImGui::BeginPopupModal(labels.errorWindow.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
		spacing();
		ImGui::TextUnformatted(errorMessage.c_str());

		spacing();
		const auto size = rightAlign(labels.ok);

		if (ImGui::Button(labels.ok.c_str(), size)) {
			ImGui::CloseCurrentPopup();
		}

		ImGui::EndPopup();
	}
}


//
//	FileSelector::addDefaultFavorites
//

void FileSelector::addDefaultFavorites() {
	const auto home = getHome();

	if (!home.empty()) {
		// these only get added when they exist
		favorites.add("Home", home);
		favorites.add(KnownDirectory::desktop);
		favorites.add(KnownDirectory::documents);
		favorites.add(KnownDirectory::downloads);
	}
}


//
//	FileSelector::addDefaultClouds
//

void FileSelector::addDefaultClouds() {
	const auto home = getHome();

	if (!home.empty()) {
		clouds.add("iCloud Drive", home / "Library" / "Mobile Documents" / "com~apple~CloudDocs");
		clouds.add("OneDrive", home / "OneDrive");
	}
}


//
//	FileSelector::addDefaultLocations
//

void FileSelector::addDefaultLocations() {
	forEachKnownLocation([this](const std::string &name, const std::filesystem::path &path) {
		 locations.add(name, path);
	});
}


//
//	FileSelector::addDefaultMedia
//

void FileSelector::addDefaultMedia() {
	const auto home = getHome();

	if (!home.empty()) {
		media.add(KnownDirectory::movies);
		media.add(KnownDirectory::music);
		media.add(KnownDirectory::pictures);
	}
}


//
//	FileSelector::updateListings
//

void FileSelector::updateListings() {
	columns.clear();

	if (state.view == View::columns) {
		for (size_t i = pathStack.size() - 1; i > 0; i--) {
			auto& column = columns.emplace_back(Column());
			column.load(pathStack[i].path, pathStack[i - 1].name);
		}

		scrollToRight = true;
	}

	listing.load(state.currentPath, state, labels);
}


//
//	FileSelector::handleEntrySelection
//

void FileSelector::handleEntrySelection(Entry& entry) {
	// handle clicking on an entry in a directory
	if (entry.isDirectory) {
		if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
			nextPath = entry.path;

		} else if (mode == Mode::selectDirectory) {
			toggleEntrySelection(entry);
		}

	} else {
		switch (mode) {
			case Mode::openFile: {
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
					selectedPath = entry.path;
					action = Action::selectedOpenFile;

				} else {
					toggleEntrySelection(entry);
				}

				break;
			}

			case Mode::saveAs: {
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
					selectedPath = entry.path;

					if (std::filesystem::exists(selectedPath)) {
						openOverWrite = true;

					} else {
						action = Action::selectedSaveAs;
					}

				} else {
					saveAsString = entry.nameString;
				}

				break;
			}

			case Mode::selectFiles: {
				toggleEntrySelection(entry);
				break;
			}

			default:
				break;
		}
	}
}


//
//	FileSelector::isOkAvailable
//

bool FileSelector::isOkAvailable() {
	// determine state of "OK" button in file selector
	switch (mode) {
		case Mode::openFile: return !selectedPath.empty(); break;
		case Mode::saveAs: return saveAsString.size(); break;
		case Mode::selectFiles: return selectedPaths.size(); break;
		case Mode::selectDirectory: return true; break;
		default: break;
	}

	return false;
}


//
//	FileSelector::handleOk
//

void FileSelector::handleOk() {
	// determine what to do with OK based on selector mode
	switch (mode) {
		case Mode::openFile:
			action = Action::selectedOpenFile;
			break;

		case Mode::saveAs:
			selectedPath = state.currentPath / saveAsString;

			if (std::filesystem::exists(selectedPath)) {
				openOverWrite = true;

			} else {
				action = Action::selectedSaveAs;
			}

			break;

		case Mode::selectFiles:
			action = Action::selectedFiles;
			break;

		case Mode::selectDirectory:
			if (selectedPath.empty()) {
				selectedPath = state.currentPath;
			}

			action = Action::selectedDirectory;
			break;

		default:
			break;
	}
}


//
//	FileSelector::spacing
//

void FileSelector::spacing() {
	// add a little bit of vertical spacing for a prettier layout
	const auto pos = ImGui::GetCursorScreenPos();
	ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + extraSpacing));
}


//
//	FileSelector::rightAlign
//

ImVec2 FileSelector::rightAlign(const std::string& button1, const std::string& button2) {
	// reposition current screen cursor to right align botton(s)
	if (button2.empty()) {
		// right align a single button
		const auto pos = ImGui::GetCursorScreenPos();
		const auto availableSpace = ImGui::GetContentRegionAvail();
		const auto size = ImVec2(ImGui::CalcTextSize(button1.c_str()).x + glyphSize.x * 2.0f, 0.0f);
		ImGui::SetCursorScreenPos(ImVec2(pos.x + availableSpace.x - size.x, pos.y));
		return size;

	} else {
		// right align two buttons
		const auto pos = ImGui::GetCursorScreenPos();
		const auto availableSpace = ImGui::GetContentRegionAvail();

		const auto size = ImVec2(
			std::max(
				ImGui::CalcTextSize(button1.c_str()).x,
				ImGui::CalcTextSize(button2.c_str()).x) + glyphSize.x * 2.0f,
			0.0f);

		ImGui::SetCursorScreenPos(ImVec2(pos.x + availableSpace.x - size.x * 2.0f - itemSpacing.x, pos.y));
		return size;
	}
}


//
//	FileSelector::grouping
//

bool FileSelector::grouping(const char* label, bool* expanded) {
	// determine position and space
	const auto pos = ImGui::GetCursorScreenPos();
	auto size = ImGui::GetContentRegionAvail();
	size.y = glyphSize.y;

	// run button action
	const bool changed = ImGui::InvisibleButton(label, size);

	if (changed) {
		*expanded = !*expanded;
	}

	// render label and state
	auto drawList = ImGui::GetWindowDrawList();
	const auto color = ImGui::GetColorU32(ImGuiCol_TextDisabled);
	drawList->AddText(pos, color, label);

	if (ImGui::IsItemHovered()) {
		const auto right = pos + ImVec2(size.x - glyphSize.x, 0.0f);
		const ImVec2 p1 = ImVec2(right + ImVec2(0.0f, glyphSize.y * 0.3f));
		const ImVec2 p2 = right + (*expanded ? ImVec2(glyphSize.x * 0.5f, glyphSize.y * 0.7f) : ImVec2(glyphSize.x, glyphSize.y * 0.5f));
		const ImVec2 p3 = right + (*expanded ? ImVec2(glyphSize.x, glyphSize.y * 0.3f) : ImVec2(0.0f, glyphSize.y * 0.7f));
		drawList->AddLine(p1, p2, color);
		drawList->AddLine(p2, p3, color);
	}

	// run result
	return changed;
}


//
//	FileSelector::inputString
//

bool FileSelector::inputString(const char* label, std::string* value) {
	// text input field with data from std::string
	const ImGuiInputTextFlags flags =
		ImGuiInputTextFlags_NoUndoRedo |
		ImGuiInputTextFlags_CallbackResize;

	return ImGui::InputText(label, value->data(), value->capacity() + 1, flags, [](ImGuiInputTextCallbackData* data) {
		if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
			std::string* value = static_cast<std::string*>(data->UserData);
			value->resize(data->BufTextLen);
			data->Buf = (char*) value->c_str();
		}

		return 0;
	}, value);
}


//
//	FileSelector::inputStringWithHint
//

bool FileSelector::inputStringWithHint(const char* label, const char* hint, std::string* value) {
	// text input field with hint with data from std::string
	const ImGuiInputTextFlags flags =
		ImGuiInputTextFlags_NoUndoRedo |
		ImGuiInputTextFlags_CallbackResize;

	return ImGui::InputTextWithHint(label, hint, value->data(), value->capacity() + 1, flags, [](ImGuiInputTextCallbackData* data) {
		if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
			std::string* value = static_cast<std::string*>(data->UserData);
			value->resize(data->BufTextLen);
			data->Buf = (char*) value->c_str();
		}

		return 0;
	}, value);
}


//
//	FileSelector::inputPath
//

bool FileSelector::inputPath(const char* label, std::string* value) {
	// text input field with data from std::string while applying naming rules for path name parts
	const ImGuiInputTextFlags flags =
		ImGuiInputTextFlags_NoUndoRedo |
		ImGuiInputTextFlags_EnterReturnsTrue |
		ImGuiInputTextFlags_CallbackResize |
		ImGuiInputTextFlags_CallbackCharFilter;

	return ImGui::InputText(label, value->data(), value->capacity() + 1, flags, [](ImGuiInputTextCallbackData* data) {
		if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
			std::string* value = static_cast<std::string*>(data->UserData);
			value->resize(data->BufTextLen);
			data->Buf = (char*) value->c_str();

		} else if (data->EventFlag == ImGuiInputTextFlags_CallbackCharFilter) {
			// MacOS illegal: /:
			// Linux illegal: /
			// Windows illegal: <>:\"/\\|?*
			// web undesirable: %&#+={}
			static const std::string illegalChars = "<>:\"/\\|?*%&#+={}";

			if (illegalChars.find(static_cast<char>(data->EventChar)) != std::string::npos) {
				return 1;
			}
		}

		return 0;
	}, value);
}


//
//	FileSelector::permissionsButton
//

void FileSelector::permissionsButton(const std::string& label, std::filesystem::perms mask) {
	// toggle entries (based on mask) for subset of permissions
	if (ImGui::Button(label.c_str())) {
		if ((newPermissions & mask) == mask) {
			newPermissions &= ~mask;

		} else {
			newPermissions |= mask;
		}
	}
}


//
//	FileSelector::permissionCheckBox
//

void FileSelector::permissionCheckBox(const std::string& label, std::filesystem::perms mask) {
	// toggle a single permission based on mask
	bool value = (newPermissions & mask) != std::filesystem::perms::none;

	if (ImGui::Checkbox(label.c_str(), &value)) {
		if (value) {
			newPermissions |= mask;

		} else {
			newPermissions &= ~mask;
		}
	}
}


//
//	FileSelector::selectEntry
//

void FileSelector::selectEntry(const std::filesystem::path& path) {
	for (auto& entry : listing) {
		if (entry.path == path) {
			selectEntry(entry);
		}
	}
}


//
//	FileSelector::selectEntry
//

void FileSelector::selectEntry(Entry& entry) {
	if (!entry.isSelected) {
		if (mode == Mode::selectFiles) {
			selectedPaths.emplace_back(entry.path);

		} else {
			listing.clearSelections();
			selectedPath = entry.path;
		}

		entry.isSelected = true;
	}
}


//
//	FileSelector::unSelectEntry
//

void FileSelector::unSelectEntry(Entry& entry) {
	if (entry.isSelected) {
		if (mode == Mode::selectFiles) {
			selectedPaths.erase(
				std::remove(
					selectedPaths.begin(),
					selectedPaths.end(),
					entry.path),
				selectedPaths.end());

		} else {
			selectedPath.clear();
		}

		entry.isSelected = false;
	}
}


//
//	FileSelector::toggleEntrySelection
//

void FileSelector::toggleEntrySelection(Entry& entry) {
	if (entry.isSelected) {
		unSelectEntry(entry);

	} else {
		selectEntry(entry);
	}
}


//
//	FileSelector::getDuplicatePathName
//

std::filesystem::path FileSelector::getDuplicatePathName(const std::filesystem::path& path) {
	// get path parts
	const auto parent = path.parent_path();
	const auto extension = path.extension().string();
	auto stem = path.stem().string();

	// adjust stem if it's already a copy
	const std::regex regex(" " + labels.copy + "( [0-9]+)?$");
	std::smatch match;

	if (std::regex_search(stem, match, regex)) {
		stem = stem.substr(0, stem.size() - match.length());
	}

	// try the first macOS duplicate variant: "filename copy.ext"
	auto candidate = parent / (stem + " " + labels.copy + extension);
	auto done = false;
	auto counter = 2;

	if (!std::filesystem::exists(candidate)) {
		done = true;
	}

	// if "filename copy.ext" also exists, start incrementing: "filename copy 2.ext", etc.
	while (!done) {
		candidate = parent / (stem + " " + labels.copy + " " + std::to_string(counter) + extension);

		if (std::filesystem::exists(candidate)) {
			counter++;

		} else {
			done = true;
		}
	}

	// return path name for duplicate
	return candidate;
}


//
//	FileSelector::Listing::load
//

bool FileSelector::Listing::load(const std::filesystem::path& targetPath, const State& state, const Labels& labels) {
	// we load to a temporary list first so we can detect errors
	std::vector<Entry> entries;
	bool success = true;

	// get system locale
	const std::locale locale("");

	// get the facets for wide characters (wstring)
	auto& ctypeFacet = std::use_facet<std::ctype<wchar_t>>(locale);
	auto& collateFacet = std::use_facet<std::collate<wchar_t>>(locale);

	try {
		for (const auto& node : std::filesystem::directory_iterator(targetPath)) {
			if (node.is_regular_file() || (node.is_directory() && isAccessible(node.path()))) {
				// create a new entry
				auto& entry = entries.emplace_back();

				// get entry metadata and set state
				entry.path = node.path();
				entry.isDirectory = node.is_directory();
				entry.size = entry.isDirectory ? 0 : node.file_size();
				entry.extension = entry.isDirectory ? "" : pathToString(entry.path.extension());
				entry.lastUpdate = node.last_write_time();
				entry.isHidden = isPathHidden(entry.path);
				entry.isSelected = false;

				// precalculate strings for faster rendering
				entry.nameString = pathToString(entry.path.filename());
				entry.typeString = entry.isDirectory ? labels.directory : entry.extension;
				entry.sizeString = entry.isDirectory ? "    ---" : entry.readableSize(labels);
				entry.dateString = entry.readableDate(labels);

				// precalculate sort string
				auto sortString = entry.path.filename().generic_wstring();
				ctypeFacet.tolower(sortString.data(), sortString.data() + sortString.size());
				entry.sortString = collateFacet.transform(sortString.data(), sortString.data() + sortString.size());
			}
		}

		clear();

		for (auto& entry : entries) {
			emplace_back(entry);
		}

		sort(state);
		path = targetPath;
		lastWriteTime = std::filesystem::last_write_time(path);

	} catch (const std::filesystem::filesystem_error&) {
		success = false;
	}

	return success;
}


//
//	FileSelector::Listing::forEach
//

void FileSelector::Listing::forEach(const State& state, const std::function<void(Entry&)>& callback) {
	// iterate through all entries in listing by calling function for each
	for (auto& entry : *this) {
		if (filter(state, entry)) {
			callback(entry);
		}
	}
}


//
//	FileSelector::Listing::clearSelections
//

void FileSelector::Listing::clearSelections() {
	// clear all entry selections
	for (auto& entry : *this) {
		entry.isSelected = false;
	}
}


//
//	FileSelector::Listing::sort
//

void FileSelector::Listing::sort(const State& state) {
	// sort current entries
	std::sort(begin(), end(), [state](const Entry& left, const Entry& right) {

		if (state.sortColumn == SortColumn::name) {
			return (state.sortOrder == SortOrder::ascending)
				? left.sortString < right.sortString
				: left.sortString > right.sortString;

		} else if (state.sortColumn == SortColumn::type) {
			return (state.sortOrder == SortOrder::ascending)
				? left.typeString < right.typeString
				: left.typeString > right.typeString;

		} else if (state.sortColumn == SortColumn::date) {
			return (state.sortOrder == SortOrder::ascending)
				? left.lastUpdate < right.lastUpdate
				: left.lastUpdate > right.lastUpdate;

		} else if (state.sortColumn == SortColumn::size) {
			return (state.sortOrder == SortOrder::ascending)
				? left.size < right.size
				: left.size > right.size;
		}

		return false;
	});
}


//
//	FileSelector::Listing::filter
//

bool FileSelector::Listing::filter(const State& state, const Entry& entry) {
	// filter entry by visibility
	if (!state.showHidden && entry.isHidden) {
		return false;
	}

	// filter entry by extension
	if (!entry.isDirectory && state.extensionFilter.size()) {
		if (std::find(state.extensionFilter.begin(), state.extensionFilter.end(), entry.extension) == state.extensionFilter.end()) {
			return false;
		}
	}

	// filter entry by user request
	if (state.userFilter.IsActive()) {
		if (!state.userFilter.PassFilter(entry.nameString.c_str())) {
			return false;
		}
	}

	return true;
}


//
//	FileSelector::Entry::readableSize
//

std::string FileSelector::Entry::readableSize(const Labels& labels) {
	// turn size into user readable string
	size_t i = 0;
	double mantissa = static_cast<double>(size);

	while (mantissa >= 1024.0) {
		mantissa /= 1024;
		i++;
	}

	mantissa = std::ceil(mantissa * 10.0) / 10.0;
	std::stringstream ss;
	ss << std::fixed << std::setw(5) << std::setprecision(1) << std::setfill(' ') << mantissa;

	switch (i) {
		case 0: ss << labels.bytes; break;
		case 1: ss << labels.kiloBytes; break;
		case 2: ss << labels.megaBytes; break;
		case 3: ss << labels.gigaBytes; break;
		case 4: ss << labels.terraBytes; break;
		case 5: ss << labels.petaBytes; break;
		case 6: ss << labels.exoBytes; break;
		default: ss << "??"; break;
	}

	return ss.str();
}


//
//	FileSelector::Entry::readableDate
//

std::string FileSelector::Entry::readableDate(const Labels& labels) {
	// turn date into user readable string
	const auto wallNow = std::chrono::system_clock::now();
	const auto fileNow = std::filesystem::file_time_type::clock::now();

	const auto duration = lastUpdate - fileNow;
	const auto sysTime = wallNow + std::chrono::duration_cast<std::chrono::system_clock::duration>(duration);

	const auto tt = std::chrono::system_clock::to_time_t(sysTime);
	std::tm localTime;

#ifdef _WIN32
	localtime_s(&localTime, &tt);

#else
	localtime_r(&tt, &localTime);
#endif

	std::stringstream ss;
	ss << std::put_time(&localTime, labels.timeFormat.c_str());
	return ss.str();
}


//
//	FileSelector::Column::load
//

bool FileSelector::Column::load(const std::filesystem::path& targetPath, const std::string& child) {
	// we load to a temporary structure first so we can detect errors
	std::vector<NamedPath> entries;
	bool success = true;

	try {
		for (const auto& node : std::filesystem::directory_iterator(targetPath)) {
			if (node.is_regular_file() || (node.is_directory() && isAccessible(node.path()))) {
				// create a new entry
				entries.emplace_back(NamedPath(pathToString(node.path().filename()), node.path()));
			}
		}

		clear();

		for (auto& entry : entries) {
			emplace_back(entry);
		}

		std::sort(begin(), end(), [](const NamedPath& p1, const NamedPath& p2) { return p1.name < p2.name; });
		path = targetPath;
		selectedChild = child;
		lastWriteTime = std::filesystem::last_write_time(path);

	} catch (const std::filesystem::filesystem_error&) {
		success = false;
	}

	return success;
}


//
//	FileSelector::Column::forEach
//

void FileSelector::Column::forEach(const State& state, const std::function<void(NamedPath&)>& callback) {
	// iterate through all entries in listing by calling function for each
	for (auto& entry : *this) {
		if (filter(state, entry)) {
			callback(entry);
		}
	}
}


//
//	FileSelector::Column::filter
//

bool FileSelector::Column::filter(const State& state, const NamedPath& entry) {
	// filter entry by visibility
	if (!state.showHidden && entry.isHidden) {
		return false;
	}

	if (!entry.isDirectory) {
		// filter entry by extension
		if (state.extensionFilter.size()) {
			if (std::find(state.extensionFilter.begin(), state.extensionFilter.end(), entry.extension) == state.extensionFilter.end()) {
				return false;
			}
		}

		// filter entry by user request
		if (state.userFilter.IsActive()) {
			if (!state.userFilter.PassFilter(entry.name.c_str())) {
				return false;
			}
		}
	}

	return true;
}


//
//	Operating System specific functions
//

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifdef APIENTRY
#undef APIENTRY
#endif

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#pragma comment(lib, "Shell32.lib")

#else
#include <pwd.h>
#include <unistd.h>

#ifdef __APPLE__
#include <sys/stat.h>

#include <CoreFoundation/CoreFoundation.h>

#include <objc/runtime.h>
#include <objc/message.h>

extern "C" {
	void *objc_autoreleasePoolPush(void);
	void objc_autoreleasePoolPop(void* pool);
}

#else
#include <fstream>
#include <mntent.h>
#endif

#endif


//
//	FileSelector::getHome
//

std::filesystem::path FileSelector::getHome() {
	// determine user's home directory and return path
#ifdef _WIN32
	PWSTR wcharPath = nullptr;

	// preferred Windows API over getenv("USERPROFILE")
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, KF_FLAG_DEFAULT, nullptr, &wcharPath))) {
		std::filesystem::path home(wcharPath);
		CoTaskMemFree(wcharPath);
		return home;
	}

	// fallback to environment variables if API fails
	const auto userProfile = std::getenv("USERPROFILE");

	if (userProfile) {
		return std::filesystem::path(userProfile);
	}

	const auto homeDrive = std::getenv("HOMEDRIVE");
	const auto homePath = std::getenv("HOMEPATH");

	if (homeDrive && homePath) {
		return std::filesystem::path(std::string(homeDrive) + std::string(homePath));
	}

#else
	// try environment first
	const auto home = std::getenv("HOME");

	if (home) {
		return std::filesystem::path(home);
	}

	// fallback: read the password database record for the current UID
	const struct passwd* pw = getpwuid(geteuid());

	if (pw && pw->pw_dir) {
		return std::filesystem::path(pw->pw_dir);
	}

#endif

	return std::filesystem::path();
}


//
//	FileSelector::isPathHidden
//

bool FileSelector::isPathHidden(const std::filesystem::path& path) {
	// empty path are treated as hidden
	if (path.empty()) {
		return true;
	}

#ifdef _WIN32
	const auto dwAttr = GetFileAttributesW(path.c_str());
	return (dwAttr == INVALID_FILE_ATTRIBUTES) ? false : ((dwAttr & FILE_ATTRIBUTE_HIDDEN) != 0);

#else
	const auto filename = pathToString(path.filename());

	if (!filename.empty() && filename[0] == '.') {
		return true;
	}

#if __APPLE__
	struct stat info;

	if (stat(pathToString(path).c_str(), &info) == 0) {
		if (info.st_flags & UF_HIDDEN) {
			return true;
		}
	}
#endif

	return false;
#endif
}


//
//	FileSelector::isAccessible
//

bool FileSelector::isAccessible(const std::filesystem::path& path) {
	// check if path exists and is a directory
	std::error_code ec;

	if (!std::filesystem::exists(path, ec) || !std::filesystem::is_directory(path, ec)) {
		return false;
	}

	// try iterating through the directory to confirm read access
	const std::filesystem::directory_iterator it(path, ec);

	if (ec) {
		return false;
	}

	return true;
}


//
//	FileSelector::getKnownDirectoryInfo
//

void FileSelector::getKnownDirectoryInfo(KnownDirectory type, std::string& name, std::filesystem::path& path) {
#if __APPLE__
	// set default values
	static const char* types[] = {
		"Desktop",
		"Documents",
		"Downloads",
		"Movies",
		"Music",
		"Pictures"
	};

	name = types[static_cast<size_t>(type)];
	std::filesystem::path home(std::getenv("HOME"));
	path = home / name;

	// use CoreFoundation to find localized display name
	CFStringRef cfPath = CFStringCreateWithCString(kCFAllocatorDefault, path.c_str(), kCFStringEncodingUTF8);
	CFURLRef cfURL = CFURLCreateWithFileSystemPath(kCFAllocatorDefault, cfPath, kCFURLPOSIXPathStyle, true);
	CFStringRef localizedNameRef = nullptr;

	if (CFURLCopyResourcePropertyForKey(cfURL, kCFURLLocalizedNameKey, &localizedNameRef, nullptr)) {
		const CFIndex length = CFStringGetLength(localizedNameRef);
		const CFIndex maxSize = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;

		std::vector<char> buffer(maxSize);
		CFStringGetCString(localizedNameRef, buffer.data(), maxSize, kCFStringEncodingUTF8);
		name = std::string(buffer.data());

		CFRelease(localizedNameRef);
	}

	CFRelease(cfURL);
	CFRelease(cfPath);

#elif _WIN32
	// set default values
	static const char* types[] = {
		"Desktop",
		"Documents",
		"Downloads",
		"Videos",
		"Music",
		"Pictures"
	};

	name = types[static_cast<size_t>(type)];
	const auto home = getHome();
	path = home / name;

	// initialize COM library
	CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

	static const KNOWNFOLDERID IDs[] = {
		FOLDERID_Desktop,
		FOLDERID_Documents,
		FOLDERID_Downloads,
		FOLDERID_Videos,
		FOLDERID_Music,
		FOLDERID_Pictures
	};

	// retrieve the known folder path
	PWSTR folderPath = NULL;

	if (SUCCEEDED(SHGetKnownFolderPath(IDs[static_cast<size_t>(type)], 0, NULL, &folderPath))) {
		path = folderPath;
		CoTaskMemFree(folderPath);
	}

	// uninitialize COM library
	CoUninitialize();

#else
	// set default values
	static const char* types[] = {
		"Desktop",
		"Documents",
		"Downloads",
		"Videos",
		"Music",
		"Pictures"
	};

	name = types[static_cast<size_t>(type)];
	const auto home = getHome();
	path = home / name;

	// locate the XDG user-dirs config file
	const char* configHome = std::getenv("XDG_CONFIG_HOME");

	std::filesystem::path configFile = configHome
		? std::filesystem::path(configHome) / "user-dirs.dirs"
		: home / ".config" / "user-dirs.dirs";

	// search the config file for the requested key
	std::ifstream file(configFile);

	if (file.is_open()) {
		static const char* keys[] = {
			"XDG_DESKTOP_DIR",
			"XDG_DOCUMENTS_DIR",
			"XDG_DOWNLOAD_DIR",
			"XDG_VIDEOS_DIR",
			"XDG_MUSIC_DIR",
			"XDG_PICTURES_DIR"
		};

		std::string key = std::string("XDG_") + keys[static_cast<size_t>(type)] + "_DIR=";
		std::string line;

		while (std::getline(file, line)) {
			// look for the specific video/movie folder variable
			if (line.rfind(key) == 0) {
				// extract the path inside the quotes
				size_t firstQuote = line.find('"');
				size_t lastQuote = line.rfind('"');

				if (firstQuote != std::string::npos &&
					lastQuote != std::string::npos &&
					lastQuote > firstQuote) {

					// replace "$HOME" placeholder with the actual home directory path (if required)
					std::string rawPath = line.substr(firstQuote + 1, lastQuote - firstQuote - 1);
					path = (rawPath.rfind("$HOME", 0) == 0) ? (home / rawPath.substr(5)) : std::filesystem::path(rawPath);
					name = pathToString(path.filename());
				}
			}
		}
	}
#endif
}


//
//	FileSelector::forEachKnownLocation
//

void FileSelector::forEachKnownLocation(std::function<void(const std::string& name, const std::filesystem::path& path)> callback) {
	// iterate through known locations like mounted volumes and drives

#if __APPLE__
	std::filesystem::path volumes{"/Volumes"};

	for (const auto& entry : std::filesystem::directory_iterator(volumes)) {
		const auto filename = pathToString(entry.path().filename());
		const auto path = std::filesystem::canonical(entry.path());

		if (filename[0] != '.' && filename.rfind("com.", 0) != 0) {
			callback(filename, path);
		}
	}

#elif defined(_WIN32)
	// get list of logical drives
	DWORD bufferLength = GetLogicalDriveStringsW(0, nullptr);
	std::vector<wchar_t> buffer(bufferLength);
	GetLogicalDriveStringsW(bufferLength, buffer.data());

	// parse the null-separated block of strings
	std::vector<wchar_t> buffer2(MAX_PATH + 1);

	for (auto drive = buffer.data(); *drive; drive += wcslen(drive) + 1) {
		// get volume name
		std::string volumeName;
		GetVolumeInformationW(drive, buffer2.data(), MAX_PATH + 1, nullptr, nullptr, nullptr, nullptr, 0);
		const auto size = static_cast<int>(wcslen(buffer2.data()));

		if (size) {
			const auto sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, buffer2.data(), size, nullptr, 0, nullptr, nullptr);

			if (sizeNeeded) {
				volumeName = std::string(sizeNeeded, 0);
				WideCharToMultiByte(CP_UTF8, 0, buffer2.data(), size, volumeName.data(), sizeNeeded, nullptr, nullptr);
			}
		}

		// convert drive to path and logical name
		std::filesystem::path path{drive};
		auto name = pathToString(path.root_name()) + " " + volumeName;

		// add to list
		callback(name, path);
	}

#else
	// open the mounted filesystems table file
	const auto file = setmntent("/proc/mounts", "r");

	if (file == nullptr) {
		return;
	}

	// iterate through each mount entry
	for (struct mntent* entry = getmntent(file); entry != nullptr; entry = getmntent(file)) {
		std::string mountPoint(entry->mnt_dir);

		// look for paths typically handled by user space managers
		if (mountPoint.rfind("/media/", 0) == 0 || mountPoint.rfind("/run/media/", 0) == 0) {
			callback(entry->mnt_fsname, entry->mnt_dir);
		}
	}

	endmntent(file);
#endif
}


//
//	FileSelector::moveToTrashCan
//

bool FileSelector::moveToTrashCan(const std::filesystem::path& path, std::string& errorMessage) {
	// determine absolute path with .. and symbolic links resolved
	const auto canonicalPath = std::filesystem::canonical(path);

#if __APPLE__
	const auto canonicalString = pathToString(canonicalPath);
	void* pool = objc_autoreleasePoolPush();

	id pathString = ((id(*)(Class, SEL, const char*)) objc_msgSend)(
		objc_getClass("NSString"),
		sel_registerName("stringWithUTF8String:"),
		canonicalString.c_str());

	id fileManager = ((id(*)(Class, SEL)) objc_msgSend)(
		objc_getClass("NSFileManager"),
		sel_registerName("defaultManager"));

	id nsurl = ((id(*)(Class, SEL, id)) objc_msgSend)(
		objc_getClass("NSURL"),
		sel_registerName("fileURLWithPath:"),
		pathString);

	id error = nullptr;

	const auto result = ((BOOL(*)(id, SEL, id, id, id*)) objc_msgSend)(
		fileManager,
		sel_registerName("trashItemAtURL:resultingItemURL:error:"),
		nsurl,
		nullptr,
		&error);

	if (result) {
		errorMessage.clear();

	} else {
		id description = ((id(*)(id, SEL)) objc_msgSend)(error, sel_registerName("localizedDescription"));
		errorMessage = ((const char* (*)(id, SEL)) objc_msgSend)(description, sel_registerName("UTF8String"));
	}

	objc_autoreleasePoolPop(pool);
	return result;

#elif _WIN32
	// double terminate string for WIN32 API
	auto canonicalString = canonicalPath.generic_wstring();
	canonicalString.push_back(L'\0');
	canonicalString.push_back(L'\0');

	// run native API
	SHFILEOPSTRUCTW fileOp = {0};
	fileOp.wFunc = FO_DELETE;
	fileOp.pFrom = canonicalString.data();
	fileOp.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT;
	const auto errorCode = SHFileOperationW(&fileOp);

	if (errorCode == 0) {
		errorMessage.clear();
		return true;

	} else {
		LPTSTR messageBuffer = nullptr;

		size_t size = FormatMessage(
			FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
			nullptr,
			errorCode,
			MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
			(LPTSTR) &messageBuffer,
			0,
			nullptr);

		if (size > 0 && messageBuffer != nullptr) {
			errorMessage = messageBuffer;

			while (!errorMessage.empty() && (errorMessage.back() == '\r' || errorMessage.back() == '\n')) {
				errorMessage.pop_back();
			}

			LocalFree(messageBuffer);

		} else {
			errorMessage = "Unknown error";
		}

		return false;
	}

#else
	// use desktop command to move files to trash
	std::string command = "gio trash '" + pathToString(canonicalPath) + "'";
	const auto result = std::system(command.c_str()) == 0;

	if (result) {
		errorMessage.clear();

	} else {
		errorMessage = "System error";
	}

	return result;
#endif
}


//
//	FileSelector::showInFinder
//

void FileSelector::showInFinder(const std::filesystem::path& path) {
	const auto rawUrl = "file://" + pathToString(std::filesystem::canonical(path));
	std::stringstream ss;

	for (auto ch : rawUrl) {
		if (isalnum(ch) ||
			ch == ':' || ch == '/' || ch == '?' || ch == '#' || ch == '@' || ch == '[' || ch == ']' ||
			ch == '!' || ch == '$' || ch == '&' || ch == '(' || ch == ')' ||
			ch == '*' || ch == '+' || ch == ',' || ch == ';' || ch == '=') {

			ss << ch;

		} else {
			ss << "%" << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(ch);
		}
	}

	const auto encodedUrl = ss.str();

#if __APPLE__
	const auto command ="open '" + encodedUrl + "'";
	[[maybe_unused]] auto result = std::system(command.c_str());

#elif _WIN32
	const auto command ="start '" + encodedUrl + "'";
	[[maybe_unused]] auto result = std::system(command.c_str());

#else
	const auto command ="xdg-open '" + encodedUrl + "'";
	[[maybe_unused]] auto result = std::system(command.c_str());
#endif
}


//
//	Icon codepoints
//

#if (defined(_MSVC_LANG) && _MSVC_LANG >= 202002L) || (__cplusplus >= 202002L)
	using CodePoint = const char8_t*;
#else
	using CodePoint = const char*;
#endif

static constexpr CodePoint folder = u8"\uf101";
static constexpr CodePoint file = u8"\uf102";
static constexpr CodePoint fileWord = u8"\uf103";
static constexpr CodePoint fileVideo = u8"\uf104";
static constexpr CodePoint filePowerpoint = u8"\uf105";
static constexpr CodePoint fileMusic = u8"\uf106";
static constexpr CodePoint fileImage = u8"\uf107";
static constexpr CodePoint fileExcel = u8"\uf108";
static constexpr CodePoint fileDocument = u8"\uf109";
static constexpr CodePoint fileDelimited = u8"\uf10a";
static constexpr CodePoint fileCog = u8"\uf10b";
static constexpr CodePoint fileCode = u8"\uf10c";
static constexpr CodePoint fileChart = u8"\uf10d";


//
//	Icons as embedded data
//

static uint8_t iconData[2992] = {
	0x00, 0x01, 0x00, 0x00, 0x00, 0x0b, 0x00, 0x80, 0x00, 0x03, 0x00, 0x30, 0x47, 0x53, 0x55, 0x42,
	0x20, 0x8b, 0x25, 0x7a, 0x00, 0x00, 0x01, 0x38, 0x00, 0x00, 0x00, 0x54, 0x4f, 0x53, 0x2f, 0x32,
	0x3a, 0x49, 0x47, 0x8c, 0x00, 0x00, 0x01, 0x8c, 0x00, 0x00, 0x00, 0x60, 0x63, 0x6d, 0x61, 0x70,
	0xf2, 0x70, 0x70, 0xed, 0x00, 0x00, 0x02, 0x24, 0x00, 0x00, 0x02, 0x18, 0x67, 0x6c, 0x79, 0x66,
	0xcb, 0x3e, 0xd2, 0xde, 0x00, 0x00, 0x04, 0x5c, 0x00, 0x00, 0x04, 0x90, 0x68, 0x65, 0x61, 0x64,
	0x57, 0x81, 0x9e, 0x2c, 0x00, 0x00, 0x00, 0xe0, 0x00, 0x00, 0x00, 0x36, 0x68, 0x68, 0x65, 0x61,
	0x00, 0x31, 0x00, 0x27, 0x00, 0x00, 0x00, 0xbc, 0x00, 0x00, 0x00, 0x24, 0x68, 0x6d, 0x74, 0x78,
	0x01, 0x38, 0x00, 0x00, 0x00, 0x00, 0x01, 0xec, 0x00, 0x00, 0x00, 0x38, 0x6c, 0x6f, 0x63, 0x61,
	0x08, 0x0c, 0x06, 0xbc, 0x00, 0x00, 0x04, 0x3c, 0x00, 0x00, 0x00, 0x1e, 0x6d, 0x61, 0x78, 0x70,
	0x01, 0x1d, 0x00, 0x44, 0x00, 0x00, 0x01, 0x18, 0x00, 0x00, 0x00, 0x20, 0x6e, 0x61, 0x6d, 0x65,
	0x14, 0xdb, 0xc2, 0xf8, 0x00, 0x00, 0x08, 0xec, 0x00, 0x00, 0x01, 0xf2, 0x70, 0x6f, 0x73, 0x74,
	0xbd, 0x2b, 0xc2, 0xd0, 0x00, 0x00, 0x0a, 0xe0, 0x00, 0x00, 0x00, 0xce, 0x00, 0x01, 0x00, 0x00,
	0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0e,
	0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xc5, 0x06, 0x6f, 0x29, 0x5f, 0x0f, 0x3c, 0xf5,
	0x00, 0x0b, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x7c, 0x25, 0xb0, 0x80, 0x00, 0x00, 0x00, 0x00,
	0x7c, 0x25, 0xb0, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x17, 0x00, 0x00, 0x00, 0x08,
	0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0e, 0x00, 0x38,
	0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x0a, 0x00, 0x00,
	0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x30,
	0x00, 0x3e, 0x00, 0x02, 0x44, 0x46, 0x4c, 0x54, 0x00, 0x0e, 0x6c, 0x61, 0x74, 0x6e, 0x00, 0x1a,
	0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x6c, 0x69, 0x67, 0x61, 0x00, 0x08,
	0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x04, 0x00, 0x04, 0x00, 0x00, 0x00, 0x01,
	0x00, 0x08, 0x00, 0x01, 0x00, 0x06, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x04, 0x00, 0x16,
	0x01, 0x90, 0x00, 0x05, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x10, 0x00, 0x00, 0x00, 0x03, 0x00, 0x0f,
	0x00, 0x10, 0x00, 0x00, 0x00, 0x0b, 0x00, 0x01, 0x00, 0x06, 0x00, 0x00, 0x02, 0x00, 0x05, 0x03,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x50, 0x66, 0x45, 0x64, 0x00, 0xc0, 0xf1, 0x01, 0xf1, 0x0d,
	0x00, 0x18, 0x00, 0x00, 0x00, 0x02, 0x00, 0x1a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00,
	0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00,
	0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00,
	0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x2c,
	0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x01, 0x6c, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x66,
	0x00, 0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0x2c, 0x00, 0x03, 0x00, 0x0a, 0x00, 0x00, 0x01, 0x6c,
	0x00, 0x04, 0x00, 0x3a, 0x00, 0x00, 0x00, 0x04, 0x00, 0x04, 0x00, 0x01, 0x00, 0x00, 0xf1, 0x0d,
	0xff, 0xff, 0x00, 0x00, 0xf1, 0x01, 0xff, 0xff, 0x00, 0x00, 0x00, 0x01, 0x00, 0x04, 0x00, 0x00,
	0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04, 0x00, 0x05, 0x00, 0x06, 0x00, 0x07, 0x00, 0x08,
	0x00, 0x09, 0x00, 0x0a, 0x00, 0x0b, 0x00, 0x0c, 0x00, 0x0d, 0x00, 0x00, 0x01, 0x06, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x0c, 0x00, 0x00, 0x00, 0x00, 0x00, 0xac, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0d,
	0x00, 0x00, 0xf1, 0x01, 0x00, 0x00, 0xf1, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xf1, 0x02,
	0x00, 0x00, 0xf1, 0x02, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0xf1, 0x03, 0x00, 0x00, 0xf1, 0x03,
	0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0xf1, 0x04, 0x00, 0x00, 0xf1, 0x04, 0x00, 0x00, 0x00, 0x04,
	0x00, 0x00, 0xf1, 0x05, 0x00, 0x00, 0xf1, 0x05, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0xf1, 0x06,
	0x00, 0x00, 0xf1, 0x06, 0x00, 0x00, 0x00, 0x06, 0x00, 0x00, 0xf1, 0x07, 0x00, 0x00, 0xf1, 0x07,
	0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0xf1, 0x08, 0x00, 0x00, 0xf1, 0x08, 0x00, 0x00, 0x00, 0x08,
	0x00, 0x00, 0xf1, 0x09, 0x00, 0x00, 0xf1, 0x09, 0x00, 0x00, 0x00, 0x09, 0x00, 0x00, 0xf1, 0x0a,
	0x00, 0x00, 0xf1, 0x0a, 0x00, 0x00, 0x00, 0x0a, 0x00, 0x00, 0xf1, 0x0b, 0x00, 0x00, 0xf1, 0x0b,
	0x00, 0x00, 0x00, 0x0b, 0x00, 0x00, 0xf1, 0x0c, 0x00, 0x00, 0xf1, 0x0c, 0x00, 0x00, 0x00, 0x0c,
	0x00, 0x00, 0xf1, 0x0d, 0x00, 0x00, 0xf1, 0x0d, 0x00, 0x00, 0x00, 0x0d, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x1c, 0x00, 0x3a, 0x00, 0x68, 0x00, 0x90, 0x00, 0xc2, 0x00, 0xee, 0x01, 0x20, 0x01, 0x4e,
	0x01, 0x76, 0x01, 0x9c, 0x01, 0xe8, 0x02, 0x1a, 0x02, 0x48, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x16, 0x00, 0x14, 0x00, 0x11, 0x00, 0x00, 0x37, 0x23, 0x22, 0x06, 0x1d, 0x01,
	0x14, 0x16, 0x3b, 0x01, 0x32, 0x36, 0x3d, 0x01, 0x34, 0x26, 0x2b, 0x01, 0x0a, 0x06, 0x01, 0x01,
	0x01, 0x01, 0x10, 0x01, 0x01, 0x01, 0x01, 0x08, 0x14, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x01, 0x01,
	0x0a, 0x01, 0x01, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x00, 0x16, 0x00, 0x02,
	0x00, 0x10, 0x00, 0x00, 0x37, 0x35, 0x17, 0x27, 0x22, 0x06, 0x1d, 0x01, 0x14, 0x16, 0x3b, 0x01,
	0x32, 0x36, 0x3d, 0x01, 0x27, 0x0d, 0x06, 0x0d, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x06,
	0x0f, 0x06, 0x06, 0x07, 0x01, 0x01, 0x10, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x06, 0x00, 0x00, 0x00,
	0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x00, 0x16, 0x00, 0x0d, 0x00, 0x1a, 0x00, 0x1d,
	0x00, 0x00, 0x37, 0x23, 0x22, 0x06, 0x1d, 0x01, 0x14, 0x16, 0x3b, 0x01, 0x32, 0x36, 0x3d, 0x01,
	0x07, 0x23, 0x27, 0x07, 0x23, 0x27, 0x33, 0x17, 0x37, 0x33, 0x17, 0x37, 0x33, 0x27, 0x35, 0x17,
	0x0e, 0x08, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x05, 0x01, 0x02, 0x02, 0x01, 0x02, 0x01,
	0x02, 0x01, 0x02, 0x01, 0x02, 0x01, 0x04, 0x06, 0x16, 0x01, 0x01, 0x10, 0x01, 0x01, 0x01, 0x01,
	0x0c, 0x0c, 0x07, 0x07, 0x09, 0x07, 0x07, 0x07, 0x07, 0x02, 0x06, 0x06, 0x00, 0x03, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x14, 0x00, 0x16, 0x00, 0x02, 0x00, 0x10, 0x00, 0x18, 0x00, 0x00, 0x37, 0x33,
	0x2f, 0x01, 0x33, 0x17, 0x15, 0x14, 0x06, 0x2b, 0x01, 0x22, 0x26, 0x3d, 0x01, 0x34, 0x36, 0x17,
	0x35, 0x07, 0x35, 0x23, 0x15, 0x33, 0x35, 0x0d, 0x06, 0x06, 0x07, 0x08, 0x06, 0x01, 0x01, 0x0c,
	0x01, 0x01, 0x01, 0x0c, 0x03, 0x07, 0x07, 0x0f, 0x06, 0x01, 0x06, 0x0c, 0x01, 0x01, 0x01, 0x01,
	0x10, 0x01, 0x01, 0x11, 0x06, 0x02, 0x02, 0x06, 0x02, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x14, 0x00, 0x16, 0x00, 0x05, 0x00, 0x13, 0x00, 0x1e, 0x00, 0x21, 0x00, 0x00,
	0x37, 0x23, 0x15, 0x33, 0x37, 0x3d, 0x01, 0x23, 0x22, 0x06, 0x1d, 0x01, 0x14, 0x16, 0x3b, 0x01,
	0x32, 0x36, 0x3d, 0x01, 0x07, 0x30, 0x07, 0x23, 0x15, 0x23, 0x35, 0x33, 0x1f, 0x01, 0x14, 0x27,
	0x35, 0x17, 0x0d, 0x02, 0x02, 0x01, 0x08, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x05, 0x01,
	0x03, 0x02, 0x05, 0x01, 0x01, 0x03, 0x06, 0x0c, 0x03, 0x01, 0x01, 0x0b, 0x01, 0x01, 0x10, 0x01,
	0x01, 0x01, 0x01, 0x0c, 0x08, 0x01, 0x03, 0x09, 0x01, 0x02, 0x01, 0x06, 0x06, 0x06, 0x00, 0x00,
	0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x00, 0x16, 0x00, 0x0d, 0x00, 0x1a, 0x00, 0x1d,
	0x00, 0x00, 0x37, 0x23, 0x22, 0x06, 0x1d, 0x01, 0x14, 0x16, 0x3b, 0x01, 0x32, 0x36, 0x3d, 0x01,
	0x07, 0x23, 0x15, 0x14, 0x06, 0x22, 0x26, 0x34, 0x36, 0x3b, 0x01, 0x35, 0x33, 0x3d, 0x01, 0x17,
	0x0e, 0x08, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x07, 0x02, 0x01, 0x02, 0x01, 0x01, 0x01,
	0x01, 0x03, 0x06, 0x16, 0x01, 0x01, 0x10, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x05, 0x05, 0x01, 0x01,
	0x01, 0x02, 0x01, 0x05, 0x02, 0x06, 0x06, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14,
	0x00, 0x16, 0x00, 0x02, 0x00, 0x10, 0x00, 0x16, 0x00, 0x1f, 0x00, 0x00, 0x37, 0x33, 0x2f, 0x01,
	0x33, 0x17, 0x15, 0x14, 0x06, 0x2b, 0x01, 0x22, 0x26, 0x3d, 0x01, 0x34, 0x36, 0x17, 0x3b, 0x01,
	0x35, 0x07, 0x2f, 0x01, 0x22, 0x06, 0x14, 0x16, 0x32, 0x36, 0x34, 0x26, 0x0d, 0x06, 0x06, 0x07,
	0x08, 0x06, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x01, 0x01, 0x09, 0x03, 0x04, 0x02, 0x04, 0x01, 0x01,
	0x01, 0x02, 0x01, 0x01, 0x0f, 0x06, 0x01, 0x06, 0x0c, 0x01, 0x01, 0x01, 0x01, 0x10, 0x01, 0x01,
	0x12, 0x08, 0x04, 0x02, 0x05, 0x01, 0x02, 0x01, 0x01, 0x02, 0x01, 0x00, 0x00, 0x03, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x14, 0x00, 0x16, 0x00, 0x0d, 0x00, 0x19, 0x00, 0x1c, 0x00, 0x00, 0x37, 0x23,
	0x22, 0x06, 0x1d, 0x01, 0x14, 0x16, 0x3b, 0x01, 0x32, 0x36, 0x3d, 0x01, 0x07, 0x23, 0x27, 0x07,
	0x23, 0x37, 0x27, 0x33, 0x17, 0x37, 0x33, 0x07, 0x3d, 0x01, 0x17, 0x0e, 0x08, 0x01, 0x01, 0x01,
	0x01, 0x0c, 0x01, 0x01, 0x04, 0x02, 0x02, 0x02, 0x02, 0x03, 0x03, 0x02, 0x02, 0x02, 0x02, 0x03,
	0x06, 0x16, 0x01, 0x01, 0x10, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x0c, 0x03, 0x03, 0x05, 0x04, 0x03,
	0x03, 0x04, 0x06, 0x06, 0x06, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14,
	0x00, 0x16, 0x00, 0x02, 0x00, 0x10, 0x00, 0x14, 0x00, 0x18, 0x00, 0x00, 0x37, 0x33, 0x2f, 0x01,
	0x33, 0x17, 0x15, 0x14, 0x06, 0x2b, 0x01, 0x22, 0x26, 0x3d, 0x01, 0x34, 0x36, 0x17, 0x35, 0x23,
	0x15, 0x37, 0x35, 0x23, 0x15, 0x0d, 0x06, 0x06, 0x07, 0x08, 0x06, 0x01, 0x01, 0x0c, 0x01, 0x01,
	0x01, 0x0a, 0x09, 0x0c, 0x0c, 0x0f, 0x06, 0x01, 0x06, 0x0c, 0x01, 0x01, 0x01, 0x01, 0x10, 0x01,
	0x01, 0x10, 0x02, 0x02, 0x04, 0x02, 0x02, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14,
	0x00, 0x17, 0x00, 0x0d, 0x00, 0x14, 0x00, 0x17, 0x00, 0x00, 0x37, 0x23, 0x22, 0x06, 0x1d, 0x01,
	0x14, 0x16, 0x3b, 0x01, 0x32, 0x36, 0x3d, 0x01, 0x0f, 0x01, 0x23, 0x37, 0x23, 0x35, 0x33, 0x27,
	0x35, 0x17, 0x0e, 0x08, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x05, 0x02, 0x03, 0x02, 0x03,
	0x06, 0x02, 0x06, 0x16, 0x01, 0x01, 0x10, 0x01, 0x01, 0x01, 0x01, 0x0c, 0x08, 0x04, 0x04, 0x05,
	0x02, 0x06, 0x06, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x16, 0x00, 0x10,
	0x00, 0x13, 0x00, 0x2d, 0x00, 0x37, 0x00, 0x00, 0x37, 0x22, 0x06, 0x1d, 0x01, 0x14, 0x16, 0x3b,
	0x01, 0x26, 0x34, 0x3e, 0x01, 0x3b, 0x01, 0x35, 0x27, 0x07, 0x17, 0x23, 0x17, 0x30, 0x31, 0x15,
	0x2b, 0x01, 0x07, 0x33, 0x15, 0x07, 0x17, 0x3b, 0x01, 0x15, 0x33, 0x35, 0x3b, 0x01, 0x37, 0x27,
	0x35, 0x37, 0x27, 0x2b, 0x01, 0x35, 0x07, 0x32, 0x15, 0x17, 0x07, 0x2b, 0x01, 0x27, 0x37, 0x33,
	0x06, 0x01, 0x01, 0x01, 0x01, 0x07, 0x01, 0x02, 0x03, 0x02, 0x01, 0x06, 0x01, 0x06, 0x06, 0x05,
	0x01, 0x02, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0x02, 0x01, 0x02, 0x01, 0x01, 0x01, 0x01, 0x02,
	0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x16, 0x01, 0x01, 0x10, 0x01, 0x01,
	0x01, 0x04, 0x03, 0x02, 0x04, 0x06, 0x01, 0x06, 0x05, 0x02, 0x02, 0x02, 0x01, 0x01, 0x02, 0x02,
	0x02, 0x01, 0x01, 0x01, 0x01, 0x02, 0x03, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x04, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x14, 0x00, 0x16, 0x00, 0x02, 0x00, 0x10, 0x00, 0x16, 0x00, 0x1c, 0x00, 0x00,
	0x37, 0x33, 0x2f, 0x01, 0x33, 0x17, 0x15, 0x14, 0x06, 0x2b, 0x01, 0x22, 0x26, 0x3d, 0x01, 0x34,
	0x36, 0x1f, 0x01, 0x37, 0x27, 0x37, 0x27, 0x17, 0x27, 0x07, 0x17, 0x07, 0x17, 0x0d, 0x06, 0x06,
	0x07, 0x08, 0x06, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x01, 0x01, 0x04, 0x01, 0x02, 0x02, 0x01, 0x07,
	0x03, 0x02, 0x02, 0x02, 0x02, 0x0f, 0x06, 0x01, 0x06, 0x0c, 0x01, 0x01, 0x01, 0x01, 0x10, 0x01,
	0x01, 0x0d, 0x04, 0x01, 0x03, 0x02, 0x01, 0x03, 0x03, 0x01, 0x02, 0x03, 0x01, 0x00, 0x00, 0x00,
	0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x14, 0x00, 0x16, 0x00, 0x02, 0x00, 0x10, 0x00, 0x14,
	0x00, 0x18, 0x00, 0x1c, 0x00, 0x00, 0x37, 0x33, 0x2f, 0x01, 0x33, 0x17, 0x15, 0x14, 0x06, 0x2b,
	0x01, 0x22, 0x26, 0x3d, 0x01, 0x34, 0x36, 0x17, 0x33, 0x35, 0x23, 0x17, 0x33, 0x35, 0x23, 0x17,
	0x33, 0x35, 0x23, 0x0d, 0x06, 0x06, 0x07, 0x08, 0x06, 0x01, 0x01, 0x0c, 0x01, 0x01, 0x01, 0x02,
	0x02, 0x02, 0x04, 0x02, 0x02, 0x04, 0x02, 0x02, 0x0f, 0x06, 0x01, 0x06, 0x0c, 0x01, 0x01, 0x01,
	0x01, 0x10, 0x01, 0x01, 0x12, 0x06, 0x06, 0x08, 0x08, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10,
	0x00, 0xc6, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x05, 0x00, 0x00, 0x00, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x07, 0x00, 0x05, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x03, 0x00, 0x05, 0x00, 0x0c, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x05,
	0x00, 0x11, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05, 0x00, 0x0b, 0x00, 0x16, 0x00, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x00, 0x05, 0x00, 0x21, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x0a, 0x00, 0x2b, 0x00, 0x26, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0b, 0x00, 0x13,
	0x00, 0x51, 0x00, 0x03, 0x00, 0x01, 0x04, 0x09, 0x00, 0x01, 0x00, 0x0a, 0x00, 0x64, 0x00, 0x03,
	0x00, 0x01, 0x04, 0x09, 0x00, 0x02, 0x00, 0x0e, 0x00, 0x6e, 0x00, 0x03, 0x00, 0x01, 0x04, 0x09,
	0x00, 0x03, 0x00, 0x0a, 0x00, 0x7c, 0x00, 0x03, 0x00, 0x01, 0x04, 0x09, 0x00, 0x04, 0x00, 0x0a,
	0x00, 0x86, 0x00, 0x03, 0x00, 0x01, 0x04, 0x09, 0x00, 0x05, 0x00, 0x16, 0x00, 0x90, 0x00, 0x03,
	0x00, 0x01, 0x04, 0x09, 0x00, 0x06, 0x00, 0x0a, 0x00, 0xa6, 0x00, 0x03, 0x00, 0x01, 0x04, 0x09,
	0x00, 0x0a, 0x00, 0x56, 0x00, 0xb0, 0x00, 0x03, 0x00, 0x01, 0x04, 0x09, 0x00, 0x0b, 0x00, 0x26,
	0x01, 0x06, 0x69, 0x63, 0x6f, 0x6e, 0x73, 0x52, 0x65, 0x67, 0x75, 0x6c, 0x61, 0x72, 0x69, 0x63,
	0x6f, 0x6e, 0x73, 0x69, 0x63, 0x6f, 0x6e, 0x73, 0x56, 0x65, 0x72, 0x73, 0x69, 0x6f, 0x6e, 0x20,
	0x31, 0x2e, 0x30, 0x69, 0x63, 0x6f, 0x6e, 0x73, 0x47, 0x65, 0x6e, 0x65, 0x72, 0x61, 0x74, 0x65,
	0x64, 0x20, 0x62, 0x79, 0x20, 0x73, 0x76, 0x67, 0x32, 0x74, 0x74, 0x66, 0x20, 0x66, 0x72, 0x6f,
	0x6d, 0x20, 0x46, 0x6f, 0x6e, 0x74, 0x65, 0x6c, 0x6c, 0x6f, 0x20, 0x70, 0x72, 0x6f, 0x6a, 0x65,
	0x63, 0x74, 0x2e, 0x68, 0x74, 0x74, 0x70, 0x3a, 0x2f, 0x2f, 0x66, 0x6f, 0x6e, 0x74, 0x65, 0x6c,
	0x6c, 0x6f, 0x2e, 0x63, 0x6f, 0x6d, 0x00, 0x69, 0x00, 0x63, 0x00, 0x6f, 0x00, 0x6e, 0x00, 0x73,
	0x00, 0x52, 0x00, 0x65, 0x00, 0x67, 0x00, 0x75, 0x00, 0x6c, 0x00, 0x61, 0x00, 0x72, 0x00, 0x69,
	0x00, 0x63, 0x00, 0x6f, 0x00, 0x6e, 0x00, 0x73, 0x00, 0x69, 0x00, 0x63, 0x00, 0x6f, 0x00, 0x6e,
	0x00, 0x73, 0x00, 0x56, 0x00, 0x65, 0x00, 0x72, 0x00, 0x73, 0x00, 0x69, 0x00, 0x6f, 0x00, 0x6e,
	0x00, 0x20, 0x00, 0x31, 0x00, 0x2e, 0x00, 0x30, 0x00, 0x69, 0x00, 0x63, 0x00, 0x6f, 0x00, 0x6e,
	0x00, 0x73, 0x00, 0x47, 0x00, 0x65, 0x00, 0x6e, 0x00, 0x65, 0x00, 0x72, 0x00, 0x61, 0x00, 0x74,
	0x00, 0x65, 0x00, 0x64, 0x00, 0x20, 0x00, 0x62, 0x00, 0x79, 0x00, 0x20, 0x00, 0x73, 0x00, 0x76,
	0x00, 0x67, 0x00, 0x32, 0x00, 0x74, 0x00, 0x74, 0x00, 0x66, 0x00, 0x20, 0x00, 0x66, 0x00, 0x72,
	0x00, 0x6f, 0x00, 0x6d, 0x00, 0x20, 0x00, 0x46, 0x00, 0x6f, 0x00, 0x6e, 0x00, 0x74, 0x00, 0x65,
	0x00, 0x6c, 0x00, 0x6c, 0x00, 0x6f, 0x00, 0x20, 0x00, 0x70, 0x00, 0x72, 0x00, 0x6f, 0x00, 0x6a,
	0x00, 0x65, 0x00, 0x63, 0x00, 0x74, 0x00, 0x2e, 0x00, 0x68, 0x00, 0x74, 0x00, 0x74, 0x00, 0x70,
	0x00, 0x3a, 0x00, 0x2f, 0x00, 0x2f, 0x00, 0x66, 0x00, 0x6f, 0x00, 0x6e, 0x00, 0x74, 0x00, 0x65,
	0x00, 0x6c, 0x00, 0x6c, 0x00, 0x6f, 0x00, 0x2e, 0x00, 0x63, 0x00, 0x6f, 0x00, 0x6d, 0x00, 0x00,
	0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x0e, 0x01, 0x02, 0x01, 0x03, 0x01, 0x04, 0x01, 0x05, 0x01, 0x06, 0x01, 0x07, 0x01, 0x08,
	0x01, 0x09, 0x01, 0x0a, 0x01, 0x0b, 0x01, 0x0c, 0x01, 0x0d, 0x01, 0x0e, 0x01, 0x0f, 0x00, 0x06,
	0x66, 0x6f, 0x6c, 0x64, 0x65, 0x72, 0x04, 0x66, 0x69, 0x6c, 0x65, 0x09, 0x66, 0x69, 0x6c, 0x65,
	0x2d, 0x77, 0x6f, 0x72, 0x64, 0x0a, 0x66, 0x69, 0x6c, 0x65, 0x2d, 0x76, 0x69, 0x64, 0x65, 0x6f,
	0x0f, 0x66, 0x69, 0x6c, 0x65, 0x2d, 0x70, 0x6f, 0x77, 0x65, 0x72, 0x70, 0x6f, 0x69, 0x6e, 0x74,
	0x0a, 0x66, 0x69, 0x6c, 0x65, 0x2d, 0x6d, 0x75, 0x73, 0x69, 0x63, 0x0a, 0x66, 0x69, 0x6c, 0x65,
	0x2d, 0x69, 0x6d, 0x61, 0x67, 0x65, 0x0a, 0x66, 0x69, 0x6c, 0x65, 0x2d, 0x65, 0x78, 0x63, 0x65,
	0x6c, 0x0d, 0x66, 0x69, 0x6c, 0x65, 0x2d, 0x64, 0x6f, 0x63, 0x75, 0x6d, 0x65, 0x6e, 0x74, 0x0e,
	0x66, 0x69, 0x6c, 0x65, 0x2d, 0x64, 0x65, 0x6c, 0x69, 0x6d, 0x69, 0x74, 0x65, 0x64, 0x08, 0x66,
	0x69, 0x6c, 0x65, 0x2d, 0x63, 0x6f, 0x67, 0x09, 0x66, 0x69, 0x6c, 0x65, 0x2d, 0x63, 0x6f, 0x64,
	0x65, 0x0a, 0x66, 0x69, 0x6c, 0x65, 0x2d, 0x63, 0x68, 0x61, 0x72, 0x74, 0x00, 0x00, 0x00, 0x00
};


//
//	renderIconGlyph
//

static void renderIconGlyph(ImDrawList* drawList, ImVec2 pos, float scale, CodePoint codepoint) {
	static ImFont* font = nullptr;

	if (!font) {
		ImFontConfig config;
		std::copy_n("Icons", 6, config.Name);
		config.FontDataOwnedByAtlas = false;

		font = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
			static_cast<void*>(iconData),
			static_cast<int>(sizeof(iconData)),
			0.0f,
			&config);
	}

	drawList->AddText(
		font,
		ImGui::GetStyle().FontSizeBase * scale,
		pos,
		ImGui::GetColorU32(ImGuiCol_TextDisabled),
		reinterpret_cast<const char*>(codepoint));
}


//
//	FileSelector::renderFile
//

void FileSelector::renderFile(ImDrawList* drawList, ImVec2 pos, float scale, const std::string& extension) {
	static std::unordered_map<std::string, CodePoint> icons = {
		{".c", fileCode},
		{".cpp", fileCode},
		{".h", fileCode},
		{".hpp", fileCode},
		{".lua", fileCode},
		{".py", fileCode},
		{".txt", fileDocument},
		{".md", fileDocument},
		{".json", fileCog},
		{".csv", fileDelimited},
		{".jpg", fileImage},
		{".jpeg", fileImage},
		{".png", fileImage},
		{".gif", fileImage},
		{".tiff", fileImage},
		{".svg", fileChart},
		{".mp4", fileVideo},
		{".mov", fileVideo},
		{".mp3", fileMusic},
		{".wav", fileMusic},
		{".aiff", fileMusic},
		{".doc", fileWord},
		{".docx", fileWord},
		{".xls", fileExcel},
		{".xlsx", fileExcel},
		{".ppt", filePowerpoint},
		{".pptx", filePowerpoint}
	};

	CodePoint codepoint = file;

	if (icons.find(extension) != icons.end()) {
		codepoint = icons[extension];
	}

	renderIconGlyph(drawList, pos, scale, codepoint);
}


//
//	FileSelector::renderFolder
//

void FileSelector::renderFolder(ImDrawList* drawList, ImVec2 pos, float scale) {
	renderIconGlyph(drawList, pos, scale, folder);
}
