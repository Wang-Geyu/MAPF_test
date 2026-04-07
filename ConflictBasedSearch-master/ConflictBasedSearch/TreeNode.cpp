#include "TreeNode.h"


TreeNode::TreeNode() = default;
TreeNode::~TreeNode() = default;


std::vector<std::vector<Cell>> TreeNode::getSolution() const
{
	return solution;
}

int TreeNode::getCost() const {
	return cost;
}

int TreeNode::getDepth() const {
	return static_cast<int>(constraints.size());
}

std::vector<Constraint> TreeNode::getConstraints() {
	return constraints;
}

TreeNode::TreeNode(const std::vector<Constraint> &constraints) {
	this->constraints = constraints;
}

void TreeNode::addConstraint(const Constraint & constaint) {
	this->constraints.emplace_back(constaint);
}

bool TreeNode::updateSolution(const Map &map,
                             const std::chrono::steady_clock::time_point* deadline) {
	LowLevelSolver solver;
	solver.setDeadline(deadline);
	solution = solver.findOptimalPaths(constraints, map);
	return !solver.timedOut();
}

void TreeNode::updateCost() {
	auto cost = 0;
	for (auto route : solution) {
		cost += route.size();
	}
	this->cost = cost;
}
