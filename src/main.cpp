/* *************************************************************************************
 * Created by oscar oscar@decsai.ugr.es: Mon 29 Aug, 2005  09:34
 * Last modified: o.garcia Fri 31 Oct, 2008  01:49
 * ********************************************************************************** */

#include "core/common/constants.hh"
#include <iostream>
#include <stdlib.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <getopt.h>
#include "core/debug/debugger.hh"
#include "core/common/termTable.hh"
#include "bindings/python/pythonWrapper.hh"
#include "input/papi.hh"
#include "core/domain/problem.hh"
#include "core/planner/controlrules.hh"
#include "core/planner/selector.hh"
#include "core/planner/plan.hh"
#include "core/engine/engine.hh"
#include "output/planwriter.hh"
#include "core/planner/search/searchconfig.hh"
#include "core/planner/search/searchstrategy.hh"
#include "core/planner/search/frontier.hh"
#include "core/planner/search/heuristic.hh"

using namespace std;

// variable that turns the parser debug mode on or off
extern int yydebug;

#include "input/papi.hh"

void sintaxis(string progName)
{
    cerr << "Syntax: " << progName << " [options] --domain_file (-d) <domain.hpdl|hddl> --problem_file (-p) <problem.hpdl|hddl>" << endl << endl;
    cerr << "Options:" << endl;
    cerr << "\t--help (-h):\tShows this screen." << endl;
    cerr << "\t--debug (-g):\tRuns the planner on debug mode." << endl;
    cerr << "\t--verbose (-v[<level>] i.e: -v1):\tSets on the verbose mode (1,2 o 3) (default 2)." << endl;
    cerr << "\t--output_file (-o) {filename}:\tWrites resulting plan in a plain text file." << endl;
    cerr << "\t--xml_file (-x) {filename}:\tWrites resulting plan in xml format." << endl;
    cerr << "\t--json_file (-j) {filename}:\tWrites resulting plan in json format." << endl;
    cerr << "\t--expansions_limit <number> :\tMaximun number of allowed expansions." << endl;
    cerr << "\t--depth_limit <number> :\tMaximun depth during expansions." << endl;
    cerr << "\t--time_limit <number> :\tMaximun time of execution, in seconds." << endl;
    cerr << "\t--seed (-s) <number> :\tRandom seed." << endl;
    cerr << "\t--search <name> :\tSearch strategy (default dfs; '--search list' lists every strategy)." << endl;
    cerr << endl << PAPI::version();
    exit(EXIT_FAILURE);
}

/**
 * Main function of the SIADEX program.
 * The different objects are initialized and a call is made to the planner.
 **/
int main(int argc, char *argv[]){
    // the domain file
    string domainf="";
    // the problem file
    string problemf="";
    // fast domain error checking is enabled by default
    bool fast = true;
    // name of the file where the planner output is written in plain text
    string fout="";
    // name of the file where the resulting plan is written in xml format
    string xml_out="";
    // file where the resulting plan is written in json format
    string json_out="";
    // verbosity level of the planner messages on screen
    int verbosity = 0;
    // Module used to make the decisions at the decision points
    Selector select;
    // expansions, depth and time limits to stop the planner
    int elimit = 0;
    int dlimit = 0;
    int tlimit = 0;
    // The object that computes the resulting plan
    Plan * plan=0;
    int seed = -1;
    // Search strategy (SearchStrategy port); dfs by default, the
    // historical search, with which the binary behaves as it always did.
    string search_name = "dfs";

    bool FLAG_TREE = false;

    // ----------------------------------------------------
    // Capture of the parameters from the command line.
    // ----------------------------------------------------

    // The option being read from the command line
    int siguiente_opcion;

    // A string listing the valid short options 
    const char* const op_cortas = "hv::gd:p:o:x:j:s:t" ;

    // The index of the option
    int option_index;

    // A structure of several arrays describing the options in long format
    const struct option op_largas[] =
    {
        {"help",	    no_argument,	    0,   'h'},
        {"verbose",	    optional_argument,	    0,   'v'},
        {"tree",	    no_argument,	    0,   't'},
        {"debug",	    no_argument,	    0,   'g'},
        {"domain_file",	    required_argument,	    0,   'd'},
        {"problem_file",    required_argument,	    0,   'p'},
        {"out_file",	    required_argument,	    0,   'o'},
        {"xml_file",	    required_argument,	    0,   'x'},
        {"json_file",	    required_argument,	    0,   'j'},
        {"seed",	    required_argument,	    0,   's'},
        {"expansions_limit",	required_argument,	0,   '1'},
        {"time_limit",	    required_argument,	    0,   '2'},
        {"depth_limit",	    required_argument,	    0,   '3'},
        {"search",	    required_argument,	    0,   '4'},
        {0,		    0,			    0,   0  }
    };

    cerr << endl;

    while (1){
        /* Call the getopt function */
        siguiente_opcion = getopt_long (argc, argv, op_cortas, op_largas, &option_index);

        if (siguiente_opcion == -1)
            break; /* No more options. Break out of the loop */

        switch (siguiente_opcion)
        {
            case 'h' : /* -h or --help */
                sintaxis(argv[0]);
                break;

            case 'v' : /* -v or --verbose */
                if(optarg){
                    verbosity = atoi(optarg);
                }
                else{
                    verbosity = 2;
                }
                if(verbosity < 0 || verbosity > 3){
                    cerr << "Invalid verbosity level (" << optarg << "), setting to default." << endl;
                    verbosity = 2 ;
                }
                break;

            case 't' : /* -t or --tree */
                // print decomposition tree
                FLAG_TREE = true;
                break;

            case 'g' : /* -g or --debug */
                // debug mode is enabled
                FLAG_DEBUG = true;
                break;

            case 'd' : /* -d or --domain_file */
                // capture the domain file
                domainf=optarg;
                break;

            case 'p' : /* -p or --problem_file */
                // capture the problem file 
                problemf=optarg;
                break;

            case 'o' :
                // capture the output file 
                fout=optarg;
                break;

            case 'x' : /* -x or --xml_file */
                // capture the xml output file 
                xml_out=optarg;
                break;

            case 'j' : /* -j or --json_file */
                json_out=optarg;
                break;

            case '1' : /* --expansions_limit */
                if(optarg)
                    elimit=atoi(optarg);
                break;

            case '2' : /* --time_limit */
                if(optarg)
                    tlimit=atoi(optarg);
                break;

            case '3' : /* --depth_limit */
                if(optarg)
                    dlimit=atoi(optarg);
                break;

            case '4' : /* --search */
                if(optarg)
                    search_name=optarg;
                break;

            case 's' : /* -s or --seed */
                if(optarg){
                    seed = atoi(optarg);
                }
                break;
            case '?' : /* invalid option */
                cerr << "Type `" << argv[0] << " --help' to get the list of available options." << endl;
                exit(EXIT_FAILURE);
                break;

            default : /* Something else? Unexpected. Abort */
                cerr << "Unexpected argument: -" << (unsigned char) siguiente_opcion << endl;
                cerr << "Type `" << argv[0] << " --help' to get the list of available options." << endl;
                exit(1);
        }
    } 

    // Anything else left on the command line is an error
    if (optind < argc){
        printf ("non-option ARGV-elements: ");
        while (optind < argc)
            printf ("%s ", argv[optind++]);
        putchar ('\n');
        abort();
    }

    // Resolve the requested search strategy before touching the files:
    // an unknown name is rejected with the list of the available ones.
    if (search_name == "list") {
        vector<string> avail = SearchStrategies::names();
        cerr << "Available search strategies:";
        for (size_t i = 0; i < avail.size(); i++)
            cerr << " " << avail[i];
        cerr << endl;
        exit(EXIT_SUCCESS);
    }
    {
        vector<string> avail = SearchStrategies::names();
        bool known = false;
        for (size_t i = 0; i < avail.size(); i++)
            if (avail[i] == search_name)
                known = true;
        if (!known) {
            cerr << "Error: unknown search strategy '" << search_name << "'." << endl;
            cerr << "Available search strategies:";
            for (size_t i = 0; i < avail.size(); i++)
                cerr << " " << avail[i];
            cerr << endl;
            exit(EXIT_FAILURE);
        }
    }

    if(seed != -1) {
        srand((unsigned int)seed);
    }
    else {
        srand((unsigned int)time(0));
    }

    // Check that both the domain file and the problem file
    // are defined
    if(domainf.length() == 0){
        cerr << "Error: Undefined domain file option --domain_file." << endl;
        cerr << "Type `" << argv[0] << " --help' to get the list of available options." << endl;
        exit(EXIT_FAILURE);
    }

    if(problemf.length() == 0 ){
        cerr << "Error: Undefined problem file option --problem_file." << endl;
        cerr << "Type `" << argv[0] << " --help' to get the list of available options." << endl;
        exit(EXIT_FAILURE);
    }


    // ----------------------------------------------------
    // Launch the planning process.
    // ----------------------------------------------------

    // tracks whether any error occurred during the planning process
    bool errors = false;
    // The session owns the model (domain, problem and term table), the
    // error stream and the planner state. They used to be module-level
    // globals.
    Engine * session = 0;
    try{
        session = new Engine();
        session->setErrorStream(&cerr);
        // this index keeps a counter of identifiers that are being assigned to
        // variables, literals, functions and constants.
        session->resetIds();
        // parse the domain and the problem file
        session->parse(domainf.c_str(),problemf.c_str(),fast);
        if(session->hasErrors())
            errors = true;
        if(FLAG_DEBUG){
            // initialize the built-in debugger
            debugger = new Debugger(session);
            if(verbosity == 0)
                verbosity = 2;
        }

        if(!errors){
            // if no errors occurred.
            // The planning algorithm is initialized
            plan = session->createPlan();

            if(FLAG_DEBUG){
                // The debugger is set as the object that takes control at the decision points
                plan->setSelector(debugger);
            }
            else {
                // Default decision rules 
                plan->setSelector(&select);
            }

            // Search configuration: the requested strategy (default dfs,
            // byte-identical to the historical one) and the same limits and flags as always.
            SearchConfig cfg;
            cfg.strategy = search_name;
            cfg.expansions_limit = elimit;
            cfg.depth_limit = dlimit;
            cfg.time_limit = tlimit;
            cfg.verbose = verbosity;
            cfg.tree = FLAG_TREE;
            plan->configureSearch(cfg);
            plan->solve();

            // Plan output goes through the PlanWriter port (see
            // output/planwriter.hh): each destination picks its adapter and
            // the planner no longer prints by itself.
            PlanStatistics stats = plan->getStatistics();

            // Text output: to the -o file, or to stdout when there is none.
            if(!fout.empty()){
                ofstream * tmp = openwfile(fout.c_str());
                TextPlanWriter().write(plan, stats, tmp);
                delete tmp;
                tmp = 0;
            }
            else{
                TextPlanWriter().write(plan, stats, &cout);
            }

            if(!xml_out.empty()){
                // XML with the plan and the temporal network.
                ofstream * tmp = openwfile(xml_out.c_str());
                XmlPlanWriter().write(plan, stats, tmp);
                delete tmp;
                tmp = 0;
            }

            if(!json_out.empty()){
                // Plain JSON with the actions and the statistics.
                ofstream * tmp = openwfile(json_out.c_str());
                JsonPlanWriter().write(plan, stats, tmp);
                delete tmp;
                tmp = 0;
            }
        }

    }
    catch(exception &e){
        cerr << "Exception caught!: " << e.what() << endl;
    }
    catch(...) {
        cerr << "Exception caught!: ??" << endl;
    }


    if(!errors && plan){
        plan->printStatistics(session->err());
    }


    delete session;

    exit(EXIT_SUCCESS);    

}
