#include "core/common/constants.hh"
#include <iomanip>
#include <sstream>
#include <iostream>
#include <deque>
#include "core/legacy/constraints/tcnm-pc2-cl.hh"
#include "core/planner/causalTable.hh"

using namespace std;

// Returns the printable value of a constraint but taking +oo and -oo into account
string PrintTConstraint(constr t);
int cortados = 0;
int directos = 0;
int CL = 0;

// Equivalent to addition but taking +oo and -oo into account
#define Plus(a,b) (a==POS_INF || b==POS_INF)? POS_INF : (a==NEG_INF||b==NEG_INF)? NEG_INF: a+b

STP::STP() {
   consistent=true;
   propagation_method=FLOYD;
   last_i = last_j = -1;
   FlagContextInfo = false;
   constraints = new vector<vector<int> >();
}


STP::~STP() {
  for(size_t i=0; i<Size(); i++) net[i].clear();
  net.clear();

  if(constraints)
      delete constraints;
  constraints = 0;
  for_each(constHistory.begin(),constHistory.end(),DeleteVector<vector<int> >());
  constHistory.clear();
}


bool STP::IsConsistent() {
  return consistent;
}

struct AddNewConstraint{
    constr t;
    void operator()(vector<constr> & v){
	v.push_back(POS_INF);
    }
};

int STP::InsertTPoint(const Task * t) {
  vector <constr> p;
  constr tc=POS_INF;

  // Adds a new column unordered with respect to the new point
  for_each(net.begin(),net.end(),AddNewConstraint());

  // Adds a new row
  net.push_back(p);
  net.back().insert(net.back().begin(),net.size(),tc);

  //Sets the value net[new][new] to <UNORDERED,0>
  net[Size()-1][Size()-1] = 0;

  if(table.size() < Size()){
      table.resize(Size(),0);
  }
  table[Size()-1] = t;

  return net.size();
}

bool STP::AddTConstraint(int i, int j, constr lower, constr upper, bool record) {
    constr l, u;


    l=getmin(-lower, Query(j,i));
    u=getmin(upper, Query(i,j));
    if (-l <=  u && consistent) {
	setValue(i,j,u);
	setValue(j,i,l);
	// Detects immediate inconsistencies.
	last_i = i;
	last_j = j;
	if(FlagContextInfo){
	    int s = getmax(i,j);
	    if(s >= (int) constraints->size())
		constraints->resize(s+1);


	    (*constraints)[i].push_back(j);
	    (*constraints)[j].push_back(i);
	}
	return true;
    }
    else
	return false;
}


// Constraint propagation
bool STP::Closure() {
  bool res=false;
  switch (propagation_method) {
  case FLOYD:
    res = FloydWarshall();
    break;
  case PC2:
    res = PathConsistency2();
    break;
  }
  return res;
}

// Exact constraint propagation
bool STP::FloydWarshall() {
  constr aux;

  consistent = true;
  for(size_t k=0; k<Size() && consistent; k++)
    for(size_t i=0; i<Size() && consistent; i++)
      for (size_t j=0; j<Size() && consistent; j++) {
	aux=getmin(Query(i,j),Plus(Query(i,k),Query(k,j)));
	setValue(i,j,aux);
	// When it detects an inconsistency it exits immediately without waiting for the loops to finish
	// Keeps the consistency member up to date
	consistent = -Query(j,i) <= Query(i,j);
      }
  return consistent;
}

// Approximate propagation: path-consistency PC-2 algorithm, incremental
//
// oscar: Added modifications
// The goal is to remove as many instructions as possible from inside the loop,
// to do so I either pull them out or try to simplify them
// the readability of the algorithm is undoubtedly damaged, but a few
// valuable seconds are gained
//
bool STP::PathConsistency2() {
    vector<pair<int,int> > queue; // Queue of paths
    unsigned int ite;

    int i, j, k, s; // Indices
    bool sumar;
    constr l1,u1,l2,u2,l3,u3,laux,uaux; // Intervals
    const Task * a, * b;

    // the size of the network is always the same
    // the index k always has the same value when initialized
    s=Size();

    // Looks for the first constraint that is not up to date
    queue.push_back(make_pair(last_i,last_j));
    ite = 0;

    // Initializes the queue of pending paths q
    // Inserts the paths to revise (k,i,j) and (k,j,i), k!= i != j
    while(ite < queue.size()){
	j = queue[ite].first;
	k = queue[ite].second;
	i= 0;
	while(i == k || i== j) i++;
	sumar = false;

	while (i < s) {
	    if(!sumar){
		swap(k,j);
		sumar = true;
	    } else {
		swap(k,j);
		sumar = false;
	    }


	    u1 = Query(i,j);
	    l1 = -Query(j,i);
	    u2 = Query(i,k);
	    l2 = -Query(k,i);
	    u3 = Query(k,j);
	    l3 = -Query(j,k);
	    // [l2,u2] = [l2,u2]+[l3,u3]
	    u2 = Plus(u2,u3);
	    l2 = Plus(l2,l3);
	    // [laux,uaux] = [l1,l2] \cap [l2,u2]
	    uaux = getmin(u1,u2);
	    laux = getmax(l1,l2);
	    // If the intersection is empty, then inconsistency
	    if (uaux < laux)
		consistent=false;
	    else {
		// If [laux,uaux] changes with respect to [l1,u1] then update and queue new propagations
		setValue(i,j,uaux);
		setValue(j,i,-laux);
		if (uaux != u1 || laux != l1) {
		    if(FlagContextInfo){
			// check whether there is a direct constraint
			vector<int>::const_iterator ri, re = (*constraints)[i].end();
			bool encontrado = false;
			for(ri = (*constraints)[i].begin(); ri != re && !encontrado; ri++){
			    if((*ri) == j)
				encontrado = true;
			}

			re = (*constraints)[j].end();
			for(ri = (*constraints)[j].begin(); ri != re && !encontrado; ri++){
			    if((*ri) == i)
				encontrado = true;
			}

			if(encontrado){
			    queue.push_back(make_pair(i,j));
			    directos++;
			}
			// check whether there is a causal link
			else {
			    a = table[i];
			    b = table[j];
			    if(causalTable.hasCausalLinks(a,b)){
				queue.push_back(make_pair(i,j));
				CL++;
			    }
			    else
				cortados++;
			}
		    }
		    else
			queue.push_back(make_pair(i,j));
		}
	    }
	    if(!sumar){
		i++;
		while(i == k || i== j) i++;
	    }
	}
	ite++;
    }
	// Returns the internal consistency flag
    return consistent;
}


bool STP::Schedule(vector <pair<int,int> > &solution) const {
  size_t i, j;
  constr lower, upper;
  bool result=true;

  // If no partial solution is passed, a new one is generated
  if (solution.empty()) {
    // Sets all the elements to -1
    for(i=0; i<Size(); i++)
      solution.push_back(make_pair(-1,-1));
  }
  // The initial point is always the absolute reference 0
  solution[0]=make_pair(0,0);
  // Computes the intersection
  for (i=1; i<Size() && result; i++) {
    lower=NEG_INF;
    upper=POS_INF;
    for (j=0; j<Size();j++)
      if (solution[j].first>=0) {
	upper = getmin(upper,Plus(solution[j].first,Query(j,i)));
	lower = getmax(lower,Plus(solution[j].first,-Query(i,j)));
      }
    solution[i]=make_pair(lower,upper); // Depending on the method (eet, let, etc...)
  }
  return result;
}

// Prints metric values
void STP::PrintValues(ostream &co, bool classic) {
  for (size_t i=0; i<Size(); i++) {
    for (size_t j=0; j<Size(); j++)
      if (classic)
	co << PrintTConstraint(Query(i,j));
      else
	co << "[" << setw(3) << PrintTConstraint(-Query(j,i)) << "," << PrintTConstraint(Query(i,j)) << "]";
    co << endl;
  }
}


string PrintTConstraint(constr t) {
  ostringstream s;

  switch(t) {
  case POS_INF:
    s << "+oo";
    break;
  case NEG_INF:
    s << "-oo";
    break;
  default:
    s << setw(3) << t;
  }
  return s.str();
}

bool STP::Overlap(int tp1_1, int tp1_2, int tp2_1, int tp2_2) {
  int l1,u1,l2,u2;
  l1 = -Query(tp1_2,tp1_1);
  u1 = Query(tp1_1,tp1_2);
  l2 = -Query(tp2_2,tp2_1);
  u2 = Query(tp2_1,tp2_2);
  if (u1 < l2 || u2 < l1)
    return false;
  else
    return true;
}


void STP::SetLevel(void){
    // create the rows, without initializing
    AdjMatrix * clon = new AdjMatrix(net.size());
    AdjMatrix::iterator i,j, e =clon->end();
    for(i = clon->begin(), j = net.begin(); i != e; i++,j++)
	(*i).insert((*i).begin(),(*j).begin(),(*j).end());
    history.push(clon);

    if(FlagContextInfo){
	vector<vector<int> > * v;
	v = new vector<vector<int> >(*constraints);
	constHistory.push_back(v);
    }
};

void STP::UnSetLevel(void){
    if(!history.empty()){
	AdjMatrix * m = history.top();
	net.swap(*m);
	history.pop();
	delete m;

	if(FlagContextInfo){
	    vector<vector<int> > * v = constHistory.back();
	    constHistory.pop_back();
	    delete constraints;
	    constraints = v;
	}
    }
}

bool STP::AddTConstraint2(int i, int j, constr lower, constr upper, bool record)
{
    if(!AddTConstraint(i,j,lower,upper,record)){
	return false;
    }
    if(!Closure()){
	return false;
    }
    return true;
};
