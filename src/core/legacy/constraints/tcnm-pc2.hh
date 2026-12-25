#ifndef __tcnm
#define __tcnm

// Headers
#include <climits>
#include <vector>
#include <ostream>
#include <vector>
#include <stack>
#include "output/xmlwriter.hh"

using namespace std;

// Types
typedef int constr;

// Auxiliary functions
#define  getmin(t1,t2)  t1 < t2 ? t1 : t2
#define  getmax(t1,t2)  t1 > t2 ? t1 : t2

// Types of propagation
#define FLOYD 0
#define PC2 1

// Predefined values
#define MAXBOUND INT_MAX
#define NEG_INF -MAXBOUND
#define POS_INF MAXBOUND

#define LEVEL -2
#define POINT -1

// Undos
struct undo_record {
  int i, j, value;
};

typedef vector<constr> AdjMatrixRow;
typedef vector<AdjMatrixRow> AdjMatrix;

/**
   @author Luis
   @brief Temporal constraint network handling. Collects qualitative and quantitative dependencies between time points. Each time point is assumed to have an integer index (i=0, ..., n-1) where n=number of time points in the network. Therefore the relations between time points refer to the use of two indices in a square adjacency matrix (i,j) where each position is a datum of type TConstraint.
 */
class STP{
 public:
  STP();
  ~STP();
  /**
     @author Luis
     @brief Returns the size of the network, that is, the number of time points
     @return An integer number (size_t)
   */
  inline size_t Size(void) const {return net.size();};

  /**
     @author Luis
     @brief Returns a reference to element i-j of the adjacency matrix.
     @param (i, j) :  The position of the network being queried, that is, the dependency that exists between time point @a i and time point @a j
     @return A reference to a TConstraint located at (i,j)
   */
  inline constr Query(int i, int j) const {return net[i][j];};

  inline void setValue(int i, int j, constr value){net[i][j]=value;};

  /**
     @author Luis
     @brief Checks the consistency of the constraints recorded in the network. Keep in mind that some constraints may be inducing a violation that will not be detected until they are propagated. For this result to be absolutely reliable the constraints must be propagated first, this is done manually by calling STP::Closure()
     @return @a true if the network is consistent, @a false if it is inconsistent
   */
  bool IsConsistent();

  /**
     @author Luis
     @brief Inserts a new time point in the network. To do so it widens the adjacency matrix with one more row and one more column. The new data are filled in as follows.
     - matrix[@a i][@a newcolumn] = (-oo, +oo), that is, they are unordered
     - matrix[@a newrow][i] = (-oo, +oo)
     - matrix[@a newrow][@a newrow] = [0,0] The main diagonal of the matrix is always [0,0]
     @return The index occupied by the inserted new time point
   */
  int InsertTPoint();

  /**
     @author Luis
     @brief Inserts a new temporal constraint between two time points. Intersects this constraint with the one already defined between (i,j)
     @param i,j The time points in question
     @param [lower,upper] The bounds of the temporal constraint such that
     - matrix[i][j] = upper
     - matrix[j][i] = -lower
     This means that the metric relation between the time points (i,j) is restricted to the numeric interval [lower,upper]. Therefore the dual relation between (j,i) is in [-upper,-lower]
     @param record (optional) determines whether this constraint is recorded or not. The reason I put this in is to be able to restore the order relation after an UNDO, but it is a generally useful facility. By default it is @a true
     @return This function can be used to detect immediate temporal inconsistencies when the
     constraint being added is inconsistent with the one that existed between the same pair of time points.
     It is a very fast detection, but, obviously it does not detect all inconsistencies,
     that is, we can add a constraint that is consistent between the given pair of time points,
     but that when propagated produces an inconsistency. This kind of inconsistency is not detected.
     For example, suppose that between points @a i and @a j there exists the constraint @e [l,u] and that
     the constraint @e [l2,u2] is added such that the intersection of @e [l,u] and @e [l2,u2] is empty.
     This is an immediate inconsistency that cannot be repaired no matter how much it is propagated.
     Well, this is the kind of inconsistency detected by this method.
     Returns @a true if no immediate inconsistency has been detected and false if one has been detected.
     !! WARNING !! If this function returns true it does not mean that the network is consistent.
     To be completely certain that the network is consistent, all the constraints must first be propagated
     with STP::Closure()
   */
  bool AddTConstraint(int i, int j, constr lower, constr upper, bool record=true);

  bool AddTConstraint2(int i, int j, constr lower, constr upper, bool record=true);

  /**
     @author Luis
     @brief Defines the constraint propagation method that will later be used by STP::Closure(). This way complete algorithms can be built that propagate in one way or another just by changing the propagation method. For now there are two methods
     - FLOYD. Exact method, it is the Floyd Warshall algorithm, of order O(n^3) n=number of time points. This method can be used at any moment, that is, a set of consecutive constraints can be inserted and, only at the end, propagated with a correct result
     - PC2. Approximate, incremental and very fast method. It is the Path-Consistency-2 (PC-2) algorithm. For the result of this propagation to be correct it is necessary to propagate the constraints every time a new constraint is inserted, since otherwise the result will be incorrect.
  */
  void setPropagationMethod(int method){propagation_method=method%2;}

  /**
     @author Luis
     @brief Query the established propagation method
     @return FLOYD or PC2, depending on the propagation method that has been established.
  */
  int getPropagationMethod(){return propagation_method;}

  /**
    @author Luis
    @brief Computes the transitive closure of the constraint network, that is, propagates the constraints.
    This is the only function that propagates constraints, the rest only query them or modify them individually.
    Therefore, in a normal process it is necessary to add constraints (with STP::InsertTConstraint or with STP::AddTConstraint)
    and, manually, call STP::Closure. There are two ways of performing the propagation.
    @return @a true if the network is consistent and @a false if the network is inconsistent.
    Regardless of the propagation method used (see STP::setPropagationMethod())
    the returned result is correct.
   */
  bool Closure();

  /**
     @author Luis
     @brief Local consistency algorithm, path-consistency PC-2. It is a necessary condition for consistency, that is, if this algorithm returns @a true the network is consistent, although it is possible that the constraints are tighter than what the algorithm returns (remember it is an approximate algorithm). But it returns @a false (inconsistency) if and only if the network is really inconsistent. Besides being faster than STP::Closure(), it allows incremental growth, that is, every time a constraint is added it is not necessary to propagate all the constraints, only the ones that change.
     @return @a true if the propagation has been correct, @a false if an inconsistency has been detected
   */
  bool PathConsistency2();

  /**
      @author Luis
      @brief FLoyd Warshall propagation algorithm (all-pairs-shortest-path). It is exact.
     @return @a true if the propagation has been correct, @a false if an inconsistency has been detected
  */
  bool FloydWarshall();

  /**
     @author Luis
     @brief Solution extraction procedure for an STP. It can be used to extract solutions (scheduling) or to complete a partially extracted solution (rescheduling). For that the vector @a solution is used. If it is empty it fills it completely, if it is partially full it fills only what is empty (a position is empty if it has a value -1, and is assigned if it has a value >= 0)
     @return @a true if a solution could be extracted or @a false if no solution exists
   */
  bool Schedule(vector <pair<int,int> > &solution) const;


  /**
    @author Luis
    @brief Prints the metric constraint network in the stream passed as argument (assumed to be text).
    @param co The output stream the printing goes to
    @param classic Determines the type of output.
    - @a classic = @a true The output is simplified, that is, matrix[i][j] \\in (-oo,+oo)
    - @a classic = @a false The output is extended, that is, matrix[i][j] = [-matrix(j,i), +matrix(i,j)]
    */
  void PrintValues(ostream &co, bool classic=false);

  /**
    @author Luis
    @brief This function detects whether two intervals specified by the time points [tp1_1,tp1_2] and [tp2_1,tp2_2] overlap
    @param   tp1_1
    @param   tp1_2 The indices of the time points of the first interval
    @param tp2_1
    @param tp2_2 The indices of the time points of the second interval
    @return @a true if the two intervals overlap, even in a single point, and @a false if they are disjoint.
    */
  bool Overlap(int tp1_1, int tp1_2, int tp2_1, int tp2_2);

  void SetLevel(void);
  void UnSetLevel(void);
  inline int getUndoLevels(void) const {return history.size();};

  /**
    @author Palao
    @brief Returns an XML description of the network
    @param co The output stream the printing goes to
    */
  void toxml(ostream &co) const {cerr << "STP::toxml No implementado" << endl;};

  void toxml(XmlWriter * writer) const {cerr << "STP::toxml No implementado" << endl;};

private:
  stack<AdjMatrix *> history;
  AdjMatrix net;  // The adjacency matrix of the order relation
  bool consistent; // Consistency flag
  int propagation_method;  // Propagation method
  int last_i, last_j;
};


#endif
