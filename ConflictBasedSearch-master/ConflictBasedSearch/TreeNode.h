#pragma once
#include <chrono>
#include "LowLevelSolver.h"
#include "util.h"

class TreeNode
{
private:
	int cost = 0;

	std::vector<Constraint> constraints;
	std::vector<std::vector<Cell>> solution;

public:
	void addConstraint(const Constraint &constaint);
	bool updateSolution(const Map &map,
	                   const std::chrono::steady_clock::time_point* deadline = nullptr);
	void updateCost();

	std::vector<std::vector<Cell>> getSolution() const;
	int getCost() const;
	/// CBS high-level depth = number of accumulated constraints (root is 0).
	int getDepth() const;

	std::vector<Constraint> getConstraints();

	TreeNode();

	TreeNode(const std::vector<Constraint> &constraints);
	~TreeNode();
};

