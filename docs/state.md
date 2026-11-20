## Preserving State

The file selector widget maintains state while the application is running
but does not maintain state between application sessions. APIs are however
available to get and set the state which allows applications to save them
wherever they want in whatever format.

``` cpp
	struct State {
		std::filesystem::path currentPath;
		std::vector<std::filesystem::path> recentPlaces;
		View view = View::list;
		bool showSideBar = true;
		bool showHidden = false;
		std::vector<std::string> extensionFilter;
		ImGuiTextFilter userFilter;
		SortColumn sortColumn = SortColumn::name;
		SortOrder sortOrder = SortOrder::ascending;
		size_t sizeBarWidthInGlyphs = 25;
		size_t columnWidthInGlyphs = 25;
		float iconScale = 4.0f;
	};

	const State& GetCurrentState();
	void RestoreState(const State& newState);
```
