#ifndef EXPANSIONTREE_HH
#define EXPANSIONTREE_HH   

#include "core/common/constants.hh"
#include <unordered_map>
#include "core/planner/stacknode.hh"

using namespace std;

typedef struct NodeTaskTree{
    NodeTaskTree(const Task * t){
	task = t;
    };

    const Task * task;
    vector<const Task *> children;
}NodeTaskTree;

typedef std::unordered_map<long, NodeTaskTree *, std::hash<long>,equal_to<long> > TaskTreeDict;
typedef TaskTreeDict::iterator ttdite;
typedef TaskTreeDict::const_iterator ttdcite;

/**
 * This class encodes the expansion tree, after obtaining a correct plan after
 * the planning process.
 */
class ExpansionTree : public SessionObject {
    public:
	/**
	 * Class constructor. It is passed as parameters the
	 * obtained plan, and the task network resulting from the expansion.
	 */
	ExpansionTree(Engine * e, const TPlan * plan, const TaskNetwork * tn);

	/**
	 * Destructor, frees the memory occupied by the object.
	 */
	~ExpansionTree();

	/**
	 * Returns the number of roots of the expansion tree.
	 */
	inline int getNumberOfRoots(void) const {return roots.size();};

	/**
	 * Returns the i-th root of the expansion tree.
	 */
	inline const Task * getRoot(int i) const {if(i<0||i>=(int)roots.size()) return 0; return roots[i];};

	/**
	 * Returns a node given a key.
	 */
	const NodeTaskTree * getNode(int k) const;

    protected:
	/**
	 * This dictionary stores the indices of the tasks
	 * for fast access to them.
	 */
	TaskTreeDict tree;
	vector<const Task *> roots;
};

#endif /* EXPANSIONTREE_HH */
