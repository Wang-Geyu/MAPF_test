// ConflictBasedSearch.cpp : This file contains the 'main' function. Program execution begins and ends there.

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>

#include "HighLevelSolver.h"
#include "LowLevelSolver.h"
#include "movingai_io.h"

std::vector<std::string> split(std::string s, char delim) {
	std::vector<std::string> result;
	std::stringstream ss(s);
	std::string item;

	while (getline(ss, item, delim)) {
		result.push_back(item);
	}
	return result;
}

namespace {

constexpr int kExitSuccess = 0;
constexpr int kExitFail = 3;
constexpr int kExitError = 4;

int getMakespan(const std::vector<std::vector<Cell>>& paths)
{
	int makespan = 0;
	for (const auto& path : paths) {
		if (!path.empty()) {
			makespan = std::max(makespan, static_cast<int>(path.size()) - 1);
		}
	}
	return makespan;
}

int getSoc(const std::vector<std::vector<Cell>>& paths)
{
	int soc = 0;
	for (const auto& path : paths) {
		if (!path.empty()) {
			soc += std::max(0, static_cast<int>(path.size()) - 1);
		}
	}
	return soc;
}

int countAgentsAtGoal(const Map& map, const std::vector<std::vector<Cell>>& paths)
{
	int count = 0;
	const auto n = std::min(map.agents.size(), paths.size());
	for (size_t i = 0; i < n; ++i) {
		if (!paths[i].empty() && paths[i].back() == map.agents[i].end) {
			++count;
		}
	}
	return count;
}

void writeBenchmarkLog(const std::string& output_path, const Map& map,
	                   const std::vector<std::vector<Cell>>& paths,
	                   const std::string& status, const std::string& plan_type,
	                   const bool feasible, const bool complete,
	                   const long long elapsed_ms, const std::string& note)
{
	if (output_path.empty()) return;
	std::ofstream log(output_path, std::ios::out);
	log << "format=mapf_bench_v2\n";
	log << "algorithm=cbs\n";
	log << "status=" << status << "\n";
	log << "plan_type=" << plan_type << "\n";
	log << "feasible=" << (feasible ? 1 : 0) << "\n";
	log << "complete=" << (complete ? 1 : 0) << "\n";
	log << "agents=" << map.agents.size() << "\n";
	log << "agents_at_goal=" << countAgentsAtGoal(map, paths) << "\n";
	log << "remaining_sum_dist=" << (complete ? 0 : -1) << "\n";
	log << "solver=cbs\n";
	log << "soc=" << getSoc(paths) << "\n";
	log << "makespan=" << getMakespan(paths) << "\n";
	log << "solver_comp_time_ms=" << elapsed_ms << "\n";
	log << "note=" << note << "\n";
	log << "starts=";
	for (const auto& agent : map.agents) {
		log << "(" << agent.start.y << "," << agent.start.x << "),";
	}
	log << "\ngoals=";
	for (const auto& agent : map.agents) {
		log << "(" << agent.end.y << "," << agent.end.x << "),";
	}
	log << "\nsolution=\n";
	const int makespan = getMakespan(paths);
	for (int t = 0; t <= makespan; ++t) {
		log << t << ":";
		for (const auto& path : paths) {
			if (path.empty()) continue;
			const auto& cell = path[std::min(t, static_cast<int>(path.size()) - 1)];
			log << "(" << cell.y << "," << cell.x << "),";
		}
		log << "\n";
	}
}

}  // namespace

Map readMapLegacy(std::string filename) {

	Map map; // Grid map
	int row, col;

	std::ifstream infile(filename);
	std::string line;

	getline(infile, line);

	auto splitted = split(line, ' ');
	row = std::stoi(splitted[0]);
	col = std::stoi(splitted[1]);

	getline(infile, line);

	// split second line to get obstacles
	std::istringstream k(line);
	std::string s;

	std::vector<std::vector<Cell>> cells;

	for (int i = 0; i < row; i++) {

		std::vector<Cell> row;
		for (int j = 0; j < col; j++) {
			row.emplace_back(Cell(i, j));
		}
		cells.emplace_back(row);
	};

	while (getline(k, s, ' ')) {

		int obstacleIndex = std::stoi(s);
		int x = obstacleIndex % row;
		int y = obstacleIndex / row;

		cells[x][y].isObstacle = true;
	}

	// next lines are agents. startIndex endIndex
	int start, end;

	std::vector<Agent> agents;

	int agentID = 0;
	while (infile >> start >> end) {

		int startX = start % row;
		int startY = start / row;

		int endX = end % row;
		int endY = end / row;

		Agent agent(agentID);
		agent.start = Cell(startX, startY);
		agent.end = Cell(endX, endY);
		std::cout << "start: "  << startX << startY;
		std::cout << " end: " << endX << endY << "\n";
		agents.emplace_back(agent);
		agentID++;
	}

	map.cells = cells;
	map.agents = agents;
	return map;
}

void printMap(const Map& map) {
	for (int i = 0; i < static_cast<int>(map.cells.size()); i++) {
		for (int j = 0; j < static_cast<int>(map.cells[0].size()); j++) {
			if (map.cells[i][j].isObstacle)
				std::cout << "X";
			else
				std::cout << "_";
		}
		std::cout << std::endl;
	}
}

void printAgents(Map map) {
	for (int i = 0; i < map.agents.size(); i++) {
		std::cout << map.agents[i].start.y;

	}
}

void testLowLevel(Map map) {
	LowLevelSolver solver;
	auto x = solver.findOptimalPaths(std::vector<Constraint>(), map);

	std::cout << x.size();
	for (int i = 0; i < x.size(); i++) {
		for (int j = 0; j < x[0].size(); j++) {
			std::cout << x[i][j].x << "," << x[i][j].y << std::endl;
		}
	}

}

unsigned int Factorial(unsigned int number) {
	return number <= 1 ? number : Factorial(number - 1)*number;
}

void printSolution(std::vector<std::vector<Cell>> optimalPaths) {

	for (auto path : optimalPaths) {
		std::cout << "Optimal path of agent \n";
		for (auto cell : path) {
			std::cout << cell.x << cell.y << "\n";
		}
	}
}


static void print_usage(const char* prog)
{
	std::cerr << "Usage:\n  " << prog << " -m <file.map> -s <file.scen>\n"
	          << "  " << prog << " -m <file.map> -s <file.scen> -o <result.txt>\n"
	          << "  " << prog << " -m <file.map> -s <file.scen> -t <time_limit_ms> -o <result.txt>\n"
	          << "  " << prog << " <file.map> <file.scen>\n"
	          << "  " << prog << "   (legacy: reads data\\\\map3.txt)\n";
}

int main(int argc, char* argv[])
{
	auto started = std::chrono::high_resolution_clock::now();

	std::string map_path;
	std::string scen_path;
	std::string output_path;
	int time_limit_ms = -1;
	const std::string legacy_path = "data\\map3.txt";

	for (int i = 1; i < argc; ++i) {
		std::string a = argv[i];
		if (a == "-h" || a == "--help") {
			print_usage(argv[0]);
			return 0;
		}
		if ((a == "-m" || a == "--map") && i + 1 < argc) {
			map_path = argv[++i];
		} else if ((a == "-s" || a == "--scen") && i + 1 < argc) {
			scen_path = argv[++i];
		} else if ((a == "-o" || a == "--output") && i + 1 < argc) {
			output_path = argv[++i];
		} else if ((a == "-t" || a == "--time-limit-ms") && i + 1 < argc) {
			time_limit_ms = std::max(-1, std::atoi(argv[++i]));
		}
	}

	if (map_path.empty() && scen_path.empty() && argc == 3) {
		std::string a1 = argv[1];
		std::string a2 = argv[2];
		if (a1.size() >= 4 && a1.compare(a1.size() - 4, 4, ".map") == 0 &&
		    a2.size() >= 5 && a2.compare(a2.size() - 5, 5, ".scen") == 0) {
			map_path = a1;
			scen_path = a2;
		}
	}

	Map map;
	if (!map_path.empty() && !scen_path.empty()) {
		if (!loadMovingAIMap(map_path, map)) {
			writeBenchmarkLog(output_path, map, {}, "error", "none", false, false, 0, "invalid_map");
			return kExitError;
		}
		if (!loadMovingAIScen(scen_path, map)) {
			writeBenchmarkLog(output_path, map, {}, "error", "none", false, false, 0, "invalid_scen");
			return kExitError;
		}
	} else if (!map_path.empty() || !scen_path.empty()) {
		std::cerr << "error: both -m/--map and -s/--scen are required for MovingAI mode.\n";
		print_usage(argv[0]);
		writeBenchmarkLog(output_path, map, {}, "error", "none", false, false, 0, "missing_map_or_scen");
		return kExitError;
	} else {
		map = readMapLegacy(legacy_path);
	}

	std::vector<std::vector<Cell>> optimalPaths;
	printMap(map);
	HighLevelSolver solver;
	optimalPaths = solver.solve(map, time_limit_ms);
	std::string status = "fail";
	std::string plan_type = "none";
	bool feasible = false;
	bool complete = false;
	std::string note;
	if (HighLevelSolver::lastSolveExact()) {
		std::cout << "[CBS] exact solution (no vertex/edge conflict)\n";
		status = "success";
		plan_type = "exact";
		feasible = true;
		complete = true;
	} else if (!optimalPaths.empty()) {
		std::cout << "[CBS] best-effort joint plan (deepest depth, then min cost; may still have conflicts)\n";
		plan_type = "joint_goal_candidate";
		complete = true;
		note = HighLevelSolver::lastSolveTimedOut()
		       ? "candidate_may_contain_conflicts;search_timeout"
		       : "candidate_may_contain_conflicts";
	} else {
		std::cout << "[CBS] no valid joint plan found\n";
		if (HighLevelSolver::lastSolveTimedOut()) {
			note = "search_timeout_no_candidate";
		}
	}
	printSolution(optimalPaths);

    auto done = std::chrono::high_resolution_clock::now();
	auto elapsedTime = std::chrono::duration_cast<std::chrono::milliseconds>(done - started).count();
	writeBenchmarkLog(output_path, map, optimalPaths, status, plan_type, feasible,
		              complete, elapsedTime, note);

	std::cout << elapsedTime << " milliseconds ";

	return HighLevelSolver::lastSolveExact() ? kExitSuccess : kExitFail;
}

