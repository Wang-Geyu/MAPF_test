#pragma once

#include <string>

#include "util.h"

// Load MovingAI .map (octile) into map.cells / clears map.agents.
bool loadMovingAIMap(const std::string& map_path, Map& map);

// Append agents from a MovingAI .scen (version 1) file. Call after loadMovingAIMap.
// Clears existing agents first. Coordinates match MovingAI: x = column, y = row;
// internally stored as Cell(row, col) i.e. Cell(y, x) to match map.cells[Cell.x][Cell.y].
bool loadMovingAIScen(const std::string& scen_path, Map& map);
