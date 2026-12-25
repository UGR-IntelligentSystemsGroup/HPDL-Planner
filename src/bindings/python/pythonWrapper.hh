#ifndef PYTHONWRAPPER_HH
#define PYTHONWRAPPER_HH
#ifdef PYTHON_FOUND

using namespace std;
#include "core/common/constants.hh"
#include <sstream>
#include <vector>

class Header;
class Unifier;
class UnifierTable;
class Engine;

/**
 * Session (Engine) that owns the siadex types exposed to the embedded
 * interpreter. It is set by the session PythonWrapper; Python callbacks do
 * not receive a context, so they resolve it through here.
 */
Engine * pythonEngine(void);

class PythonWrapper
{
    public:
	PythonWrapper(void);
	PythonWrapper(Engine * e);

	void setEngine(Engine * e);
	Engine * getEngine(void) const;
	/** Error stream of the wrapper session (cerr when there is no session). */
	static ostream * errOf(void);

	~PythonWrapper(void);

	/* return null on error */
	PyObject * parse(const Header * func, const char * code);

	bool exec(PyObject * pCode, const Header * func, const Unifier * context, UnifierTable * u, double * res) const;

	/**
	 * Loads the modules needed to run certain
	 * python algorithms
	 */
	void loadModule(const char * module);

	/**
	 * Loads the next python file into the interpreter and runs it.
	 */
	void loadFile(const char * name);

	/**
	 * Compiles the python code passed as an argument
	 * and queues it for execution in the interpreter.
	 * During the parsing process there are SIADEX elements
	 * that are only available at run time.
	 * For that reason a queue is implemented where the code is stored
	 * until the start of the planning phase
	 * where it is executed.
	 */
	int loadStr(const char * code);

	/**
	 * Runs the code that is pending execution
	 * in the queue.
	 */
	int execQueue(void);

    private:
	void initInterpreter(void);
	// The dictionary where python keeps the references to the objects
	PyObject * pDict;
	// Vector holding the references to the loaded modules
	vector<PyObject *> modules;
	// Stack of code pending execution.
	vector<string> queue;
	// Session that owns the interpreter
	Engine * engine;

	/**
	 * This function is for internal use.
	 * Given a python object it adds it to the unifier table.
	 * /param pObj the python object
	 * /param ut the unifier table
	 * /param The identifier of the variable to make the substitution
	 * /param The size of the unifier table before modifying it.
	 * /param Flag to improve the efficiency of the method, tells whether the object
	 * python that is going to be added is the last one or not
	 */
	bool addUnifier(PyObject * pObj, UnifierTable * ut, int v, int size, bool last) const;

};

#else
#define PyObject int
class Header;
class Unifier;
class UnifierTable;

class Engine;

class PythonWrapper
{
    public:
	PythonWrapper(void) : engine(0) {};
	void setEngine(Engine * e) {engine = e;}
	Engine * getEngine(void) const {return engine;}
	static ostream * errOf(void) {return &cerr;}

	PyObject * parse(const Header * func, const char * code)
	{
	    return 0;
	};

    /**
     * Loads the modules needed to run certain
     * python algorithms
     */
    void loadModule(const char * module) {};
    void loadFile(const char * name) {};
    void loadStr(const char * code) {};
    bool exec(PyObject * pCode, const Header * func, const Unifier * context, UnifierTable * u, double * res) const{return true;};
    int execQueue(void) {return 0;}
    private:
    Engine * engine;
};
#endif
#endif
