#include "HighLevelSolver.h"
#include <optional>
#include <vector>
#include <algorithm>
#include <climits>

namespace {
bool deadlineExceeded(const std::chrono::steady_clock::time_point* deadline)
{
	return deadline != nullptr && std::chrono::steady_clock::now() >= *deadline;
}

bool jointPathsValid(const TreeNode& n, const Map& map)
{
	const auto& sol = n.getSolution();
	if (sol.size() != map.agents.size()) {
		return false;
	}
	for (size_t i = 0; i < sol.size(); ++i) {
		if (sol[i].empty()) {
			return false;
		}
		if (!(sol[i].front() == map.agents[i].start)) {
			return false;
		}
		if (!(sol[i].back() == map.agents[i].end)) {
			return false;
		}
	}
	return true;
}

void considerBestPartial(TreeNode& best, bool& have, const TreeNode& cand, const Map& map)
{
	if (!jointPathsValid(cand, map)) {
		return;
	}
	if (!have) {
		best = cand;
		have = true;
		return;
	}
	const int dc = cand.getDepth();
	const int db = best.getDepth();
	if (dc > db || (dc == db && cand.getCost() < best.getCost())) {
		best = cand;
	}
}

int minCostInTree(const std::vector<TreeNode>& tree)
{
	int m = INT_MAX;
	for (const auto& n : tree) {
		if (n.getCost() < m) {
			m = n.getCost();
		}
	}
	return m;
}

TreeNode popMinCostNode(std::vector<TreeNode>& tree)
{
	const int minC = minCostInTree(tree);
	auto it = std::find_if(tree.begin(), tree.end(),
	                       [minC](const TreeNode& n) { return n.getCost() == minC; });
	TreeNode P = std::move(*it);
	tree.erase(it);
	return P;
}

}  // namespace

bool HighLevelSolver::last_solve_exact_ = false;
bool HighLevelSolver::last_solve_timed_out_ = false;

HighLevelSolver::HighLevelSolver() = default;
HighLevelSolver::~HighLevelSolver() = default;


// Returns true if there is a conflict between two given routes
bool HighLevelSolver::hasConflict(const std::vector<Cell> &route1, const std::vector<Cell> &route2) {
	auto min_index = std::min(route1.size(), route2.size());
	for (size_t i = 0; i < min_index; i++) {
		if (route1[i] == route2[i])
			return true;
	}
	return false;
}

bool HighLevelSolver::hasConflict(const TreeNode &node) {
	auto solutions = node.getSolution();
	for (int i = 0; i < static_cast<int>(solutions.size()); i++) {
		for (int j = i + 1; j < static_cast<int>(solutions.size()); j++) {
			if (hasConflict(solutions[i], solutions[j]))
				return true;
		}
	}
	return false;
}

// Returns true if there is an edge conflict between two routes.
bool HighLevelSolver::hasEdgeConflict(const std::vector<Cell> &route1, const std::vector<Cell> &route2) {
	if (route1.size() < 2 || route2.size() < 2) {
		return false;
	}
	auto min_route_size = std::min(route1.size(), route2.size()) - 1;
	for (size_t i = 0; i < min_route_size; i++) {
		if (route1[i] == route2[i + 1] && route1[i + 1] == route2[i])
			return true;
	}
	return false;
}

bool HighLevelSolver::hasEdgeConflict(const TreeNode &node) {
	auto solutions = node.getSolution();

	for (int i = 0; i < static_cast<int>(solutions.size()); i++) {
		for (int j = i + 1; j < static_cast<int>(solutions.size()); j++) {
			if (hasEdgeConflict(solutions[i], solutions[j]))
				return true;
		}
	}
	return false;
}

Conflict HighLevelSolver::getFirstConflict(const TreeNode &P) {
	auto solutions = P.getSolution();

	// Look for normal conflicts first
	for (int i = 0; i < static_cast<int>(solutions.size()); i++) {
		for (int j = i + 1; j < static_cast<int>(solutions.size()); j++) {
			auto min_index = std::min(solutions[i].size(), solutions[j].size());
			for (size_t k = 0; k < min_index; k++) {
				if (solutions[i][k] == solutions[j][k])
					return Conflict(i, j, solutions[i][k], solutions[i][k], static_cast<int>(k));
			}
		}
	}

	// Look for Edge Conflicts if there is no normal conflicts
	for (int i = 0; i < static_cast<int>(solutions.size()); i++) {
		for (int j = i + 1; j < static_cast<int>(solutions.size()); j++) {
			if (solutions[i].size() < 2 || solutions[j].size() < 2) {
				continue;
			}
			auto min_index = std::min(solutions[i].size(), solutions[j].size()) - 1;
			for (size_t k = 0; k < min_index; k++) {
				auto route1 = solutions[i];
				auto route2 = solutions[j];
				if (route1[k] == route2[k + 1] && route1[k + 1] == route2[k])
					return Conflict(i, j, route1[k + 1], route2[k + 1], static_cast<int>(k));
			}
		}
	}
	// Trivial. It is assured that this method is called only when there is conflict
	return Conflict(0, 0, Cell(0, 0), Cell(0, 0), 0);
}


// Returns min cost on tree
int HighLevelSolver::getMinCost(const std::vector<TreeNode> &tree) {
	return minCostInTree(tree);
}

// Returns first node with minCost
TreeNode HighLevelSolver::findBestNode(const std::vector<TreeNode> &tree) {
	auto minCost = getMinCost(tree);
	for (const auto &node : tree) {
		if (node.getCost() == minCost)
			return node;
	}
	return TreeNode();
}

inline bool HighLevelSolver::isEmpty(const std::vector<TreeNode> &tree) {
	return tree.empty();
}

std::vector<std::vector<Cell>> HighLevelSolver::solve(const Map &map, int time_limit_ms) {
	last_solve_exact_ = false;
	last_solve_timed_out_ = false;

	std::optional<std::chrono::steady_clock::time_point> deadline;
	if (time_limit_ms > 0) {
		deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(time_limit_ms);
	}
	const auto* deadline_ptr = deadline ? &deadline.value() : nullptr;

	std::vector<TreeNode> tree;
	TreeNode bestPartial;
	bool haveBestPartial = false;

	TreeNode root;
	if (!root.updateSolution(map, deadline_ptr)) {
		last_solve_timed_out_ = true;
		return std::vector<std::vector<Cell>>();
	}
	root.updateCost();

	if (!jointPathsValid(root, map)) {
		return std::vector<std::vector<Cell>>();
	}
	considerBestPartial(bestPartial, haveBestPartial, root, map);
	tree.push_back(std::move(root));

	int cbs_iterations = 0;
	const int kMaxCbsIterations = 5000;

	while (!isEmpty(tree)) {
		if (deadlineExceeded(deadline_ptr)) {
			last_solve_timed_out_ = true;
			return haveBestPartial ? bestPartial.getSolution()
			                       : std::vector<std::vector<Cell>>();
		}
		if (++cbs_iterations > kMaxCbsIterations) {
			last_solve_exact_ = false;
			return haveBestPartial ? bestPartial.getSolution()
			                       : std::vector<std::vector<Cell>>();
		}

		TreeNode P = popMinCostNode(tree);
		considerBestPartial(bestPartial, haveBestPartial, P, map);

		if (!hasEdgeConflict(P) && !hasConflict(P)) {
			last_solve_exact_ = true;
			return P.getSolution();
		}

		if (hasConflict(P)) {
			auto conflict = getFirstConflict(P);

			for (int i = 0; i < 2; i++) {
				TreeNode A(P.getConstraints());

				auto newConstraint = Constraint(conflict.conflictedAgentsID.first, conflict.cell1, conflict.time);

				if (i == 1) {
					newConstraint = Constraint(conflict.conflictedAgentsID.second, conflict.cell2, conflict.time);
				}

				A.addConstraint(newConstraint);
				if (!A.updateSolution(map, deadline_ptr)) {
					last_solve_timed_out_ = true;
					return haveBestPartial ? bestPartial.getSolution()
					                       : std::vector<std::vector<Cell>>();
				}
				A.updateCost();

				if (jointPathsValid(A, map)) {
					considerBestPartial(bestPartial, haveBestPartial, A, map);
					tree.emplace_back(std::move(A));
				}
			}
		} else if (hasEdgeConflict(P)) {
			auto conflict = getFirstConflict(P);

			for (int i = 0; i < 2; i++) {
				TreeNode A(P.getConstraints());

				auto newConstraint = Constraint(conflict.conflictedAgentsID.first, conflict.cell1, conflict.time - 1);
				auto constrain2 = Constraint(conflict.conflictedAgentsID.first, conflict.cell2, conflict.time);
				if (i == 1) {
					newConstraint = Constraint(conflict.conflictedAgentsID.second, conflict.cell2, conflict.time - 1);
					constrain2 = Constraint(conflict.conflictedAgentsID.second, conflict.cell1, conflict.time);
				}

				A.addConstraint(newConstraint);
				A.addConstraint(constrain2);
				if (!A.updateSolution(map, deadline_ptr)) {
					last_solve_timed_out_ = true;
					return haveBestPartial ? bestPartial.getSolution()
					                       : std::vector<std::vector<Cell>>();
				}
				A.updateCost();

				if (jointPathsValid(A, map)) {
					considerBestPartial(bestPartial, haveBestPartial, A, map);
					tree.emplace_back(std::move(A));
				}
			}
		}
	}

	last_solve_exact_ = false;
	return haveBestPartial ? bestPartial.getSolution() : std::vector<std::vector<Cell>>();
}
