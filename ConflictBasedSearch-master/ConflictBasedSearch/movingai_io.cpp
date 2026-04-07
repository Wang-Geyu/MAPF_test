#include "movingai_io.h"

#include <fstream>
#include <iostream>
#include <regex>
#include <sstream>
#include <vector>

static std::vector<std::string> split_tab_line(const std::string& line)
{
	std::vector<std::string> out;
	std::string cur;
	for (char c : line) {
		if (c == '\t') {
			out.push_back(cur);
			cur.clear();
		} else {
			cur.push_back(c);
		}
	}
	out.push_back(cur);
	return out;
}

static bool is_obstacle_char(char c)
{
	return c == '@' || c == 'T';
}

bool loadMovingAIMap(const std::string& map_path, Map& map)
{
	std::ifstream file(map_path);
	if (!file) {
		std::cerr << "error: cannot open map file: " << map_path << std::endl;
		return false;
	}

	std::string line;
	std::smatch m;
	const std::regex r_height(R"(height\s+(\d+))");
	const std::regex r_width(R"(width\s+(\d+))");
	const std::regex r_map_kw(R"(^\s*map\s*$)");

	int height = 0;
	int width = 0;
	bool in_map_section = false;

	while (std::getline(file, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty()) {
			continue;
		}
		if (std::regex_search(line, m, r_height)) {
			height = std::stoi(m[1].str());
		}
		if (std::regex_search(line, m, r_width)) {
			width = std::stoi(m[1].str());
		}
		if (std::regex_match(line, r_map_kw)) {
			in_map_section = true;
			break;
		}
	}

	if (!in_map_section || height <= 0 || width <= 0) {
		std::cerr << "error: invalid MovingAI map header (need height/width/map): " << map_path << std::endl;
		return false;
	}

	map.cells.clear();
	map.agents.clear();
	map.cells.resize(static_cast<size_t>(height));

	int y = 0;
	while (y < height && std::getline(file, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty()) {
			continue;
		}
		if (static_cast<int>(line.size()) < width) {
			std::cerr << "error: map row " << y << " shorter than width " << width << std::endl;
			return false;
		}
		map.cells[static_cast<size_t>(y)].resize(static_cast<size_t>(width));
		for (int x = 0; x < width; ++x) {
			const char ch = line[static_cast<size_t>(x)];
			Cell cell(y, x);
			cell.isObstacle = is_obstacle_char(ch);
			map.cells[static_cast<size_t>(y)][static_cast<size_t>(x)] = cell;
		}
		++y;
	}

	if (y != height) {
		std::cerr << "error: expected " << height << " map rows, got " << y << std::endl;
		return false;
	}

	return true;
}

bool loadMovingAIScen(const std::string& scen_path, Map& map)
{
	std::ifstream file(scen_path);
	if (!file) {
		std::cerr << "error: cannot open scenario file: " << scen_path << std::endl;
		return false;
	}

	map.agents.clear();

	std::string line;
	int agent_id = 0;
	while (std::getline(file, line)) {
		if (!line.empty() && line.back() == '\r') {
			line.pop_back();
		}
		if (line.empty()) {
			continue;
		}
		if (line.rfind("version", 0) == 0) {
			continue;
		}

		const std::vector<std::string> tok = split_tab_line(line);
		if (tok.size() < 9) {
			continue;
		}

		const int map_w = std::stoi(tok[2]);
		const int map_h = std::stoi(tok[3]);
		const int sx = std::stoi(tok[4]);
		const int sy = std::stoi(tok[5]);
		const int gx = std::stoi(tok[6]);
		const int gy = std::stoi(tok[7]);

		if (!map.cells.empty()) {
			const int gh = static_cast<int>(map.cells.size());
			const int gw = static_cast<int>(map.cells[0].size());
			if (map_w != gw || map_h != gh) {
				std::cerr << "error: scenario map size " << map_w << "x" << map_h
				          << " does not match loaded map " << gw << "x" << gh << std::endl;
				return false;
			}
		}

		if (sx < 0 || sx >= map_w || sy < 0 || sy >= map_h ||
		    gx < 0 || gx >= map_w || gy < 0 || gy >= map_h) {
			std::cerr << "error: agent " << agent_id << " coordinates out of bounds\n";
			return false;
		}

		if (!map.cells.empty()) {
			if (map.cells[static_cast<size_t>(sy)][static_cast<size_t>(sx)].isObstacle ||
			    map.cells[static_cast<size_t>(gy)][static_cast<size_t>(gx)].isObstacle) {
				std::cerr << "error: agent " << agent_id
				          << " start or goal lies on an obstacle\n";
				return false;
			}
		}

		Agent a(agent_id);
		a.start = Cell(sy, sx);
		a.end = Cell(gy, gx);
		map.agents.push_back(a);
		++agent_id;
	}

	if (map.agents.empty()) {
		std::cerr << "error: no agents parsed from scenario: " << scen_path << std::endl;
		return false;
	}

	return true;
}
