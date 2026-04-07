#pragma once
#include <chrono>
#include "TreeNode.h"
#include "util.h"

class HighLevelSolver
{
private:
	static bool last_solve_exact_;
	static bool last_solve_timed_out_;
	static inline bool isEmpty(const std::vector<TreeNode> &tree);
	static bool hasConflict(const std::vector<Cell> &route1, const std::vector<Cell> &route2);
	static bool hasConflict(const TreeNode &P);
	static bool hasEdgeConflict(const std::vector<Cell> &route1, const std::vector<Cell> &route2);
	static bool hasEdgeConflict(const TreeNode &P);
	static int getMinCost(const std::vector<TreeNode> &tree);
	static Conflict getFirstConflict(const TreeNode &P);
	static TreeNode findBestNode(const std::vector<TreeNode> &tree);

public:
	HighLevelSolver();
	~HighLevelSolver();
	static std::vector<std::vector<Cell>> solve(const Map &map, int time_limit_ms = -1);
	/// True iff last solve() returned a conflict-free joint plan.
	static bool lastSolveExact() { return last_solve_exact_; }
	/// True iff last solve() stopped because the internal time budget expired.
	static bool lastSolveTimedOut() { return last_solve_timed_out_; }
};
