#ifndef __tcnm3
#define __tcnm3

// Headers
#include <climits>
#include <vector>
#include <ostream>
#include <queue>
#include <stack>
#include "output/xmlwriter.hh"
//
using namespace std;

// Types
typedef int constr;

// Helper functions
#define  getmin(t1,t2)  t1 < t2 ? t1 : t2
#define  getmax(t1,t2)  t1 > t2 ? t1 : t2


// Predefined values. By default infinity,
// but they might be used with the max known temporal horizont
#define MAXBOUND INT_MAX/2
#define NEG_INF -MAXBOUND
#define POS_INF MAXBOUND

// Constants for dependencies
#define NIL -1

// Intermediate types
typedef struct{
  int i, j;  // Indices of the time points
  constr lower, upper; // Constraint values
  int lb, ub;  // Cursors into the lb and ub dependency chains (time point indices)
  constr blower, bupper; // Backups of the key values
  int blb, bub;
} constraint_row;

typedef struct {
  constr lower, upper; // Values of STP[0, timepoint]
  int lb, ub;  // Cursors into the dependency chains (constraint indices)
  constr earliest, latest; // Values resulting from the schedule
  int blb, bub;
  constr blower, bupper;
} timepoint_row;

/**
   @author Luis
   @brief Management of temporal constraint networks. Collects qualitative and quantitative dependencies between time points. Each time point is assumed to have an integer index (i=0, ..., n-1) where n = number of time points in the network. Therefore the relations between time points are expressed using two indices in a square adjacency matrix (i,j) where each position is a datum of type TConstraint.
 */
class STP{
 public:
  STP();
  ~STP();
  /**
     @author Luis
     @brief Returns the size of the network, i.e. the number of time points
     @return An integer number (size_t)
   */
  inline size_t Size(void) const {return TimePoints.size();};

  /**
     @author Luis
     @brief Returns the limits [lower_i, upper_i] of the i-th time point
     @param (i) :  The index being queried
     @return A pair of values [\a lower_i, ,\a upper_i]
   */
  pair<constr,constr> Query(int i);
  constr Query(int i, int j);


  /**
     @author Luis
     @brief Checks the consistency of the constraints registered in the network. Keep in mind that some constraints may be inducing a violation that will not be detected until they are propagated. For this result to be fully reliable the constraints must first be propagated; this is done manually by calling STP::Closure()
     @return @a true if the network is consistent, @a false if it is inconsistent
   */
  bool IsConsistent();

  /**
     @author Luis
     @brief Resets the network after an inconsistency has been detected.
     Sets all ub and lb to NIL, lower to 0 and upper to POS_INF,
     Then it will be necessary to call STP::Closure()
   */
  void Reset();

  void Backup();
  void Restore();

  /**
     @author Luis
     @brief Inserts a new time point into the network. The default limits of this new time point are [0, +oo)
     @return The index occupied by the newly inserted time point
   */
  int InsertTPoint();

  /**
     @author Luis
     @brief Inserts a new temporal constraint between two time points. Once one or more constraints have been added, it will be necessary to propagate them with STP::Closure()
     @param i,j The time points in question
     @param [lower,upper] The bounds of the temporal constraint
   */
  void AddTConstraint(int i, int j, constr lower, constr upper);
  bool AddTConstraint2(int i, int j, constr lower, constr upper, bool record=true);


  /**
    @author Luis
    @brief Computes the transitive closure of the constraint network, that is, it propagates the constraints.
    @return @a true if the network is consistent and @a false if the network is inconsistent.
   */
  bool Closure(); // Propagate only the last constraints

  /**
     @author Luis
     @brief This function resets the limit values of a schedule. It must ALWAYS be called before the function STP::Schedule(), both for scheduling and for rescheduling
   */
  void ResetSchedule();

  /**
     @author Luis
     @brief Solution extraction procedure for an STP. It can be used to extract solutions (scheduling) or to complete a partially extracted solution (rescheduling). A solution associates a pair of values <e,l> to each timepoint. The value @a e is the earliest time and @l the latest time. For this the vector @a solution is used. If it is empty it fills it completely, if it is partially full it fills only what is empty (a position is empty if it contains a pair <-1,-1>, and is assigned if it contains a pair <e,l> e,l >= 0)
     @return @a true if a solution could be extracted or @a false if there is no solution
   */
  bool Schedule(vector <pair<constr, constr> > &solution);

  /**
     @author Luis
     @brief Establishes a new undo level
     @return The level that was set
   */
  size_t SetLevel(void);
  /**
     @author Luis
     @brief Undoes the last modifications back to the previous undo level. It must be said that memory is not replicated and that the undo changes are incremental.
   */
  void UnSetLevel(void);

  /**
     @author Luis
     @brief returns the number of undo levels that are active. By default there is always one, the one that resets the STP to its initial state (no points and no constraints)
   */
  size_t getUndoLevels(void);


  /**
    @author Luis
    @brief Prints the metric constraint network to the stream passed as argument (assumed to be text).
    @param co The output stream the printing goes to
    */
  void PrintValues(ostream &co);

  /**
    @author Palao
    @brief Returns an XML description of the network
    @param co The output stream the printing goes to
    */
  void toxml(ostream &co) const;

  void toxml(XmlWriter * writer) const;

  // Private propagation functions
  //
  // MOVE TO private:  !!
  //
  bool ReviseConstraints(size_t constraint, bool &bi, bool &bj);
  bool ReviseSchedule(size_t constraint, bool &bi, bool &bj);
  bool Closure(queue <size_t>& q); // Propagate a set of constraints
  bool ClosureSchedule(queue <size_t>& q); // Propagate a set of constraints during the schedule
  // Checks that there are no lb/ub cycles containing the node node
  bool Follow_lb(size_t node, vector <bool> &visited);
  bool Follow_ub(size_t node, vector <bool> &visited);
  // Extraction of dependency subtrees (needed for the undos)
  void sub_net_arc_lb(size_t node, queue <size_t> &q);
  void sub_net_arc_ub(size_t node, queue <size_t> &q);
  // Update of the constraints on undo
  void UpdateSubNetwork(queue <size_t> & q);
  // Removes the last constraint
  void PopConstraint();
  // Removes the last Time point
  void PopTimePoint();


private:
  // Storage for constraints
  vector <constraint_row> Constraints;
  // Storage for time points
  vector <timepoint_row> TimePoints;
  // History of levels (#timepoints, #constraints)
  vector <pair <size_t, size_t> > history;

  bool consistent; // Consistency flag
  int propagation_method;  // Propagation method
  size_t constraints_processed;  // The first ones are processed
};


#endif
