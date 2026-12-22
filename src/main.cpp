/* *************************************************************************************
 * Created by oscar oscar@decsai.ugr.es: lun 29 ago, 2005  09:34
 * Last modified: o.garcia vie 31 oct, 2008  01:49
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

// variable que activa o desactiva el modo de depuracion del parser
extern int yydebug;

extern void check_key(void);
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
 * Funci�n main del programa SIADEX.
 * Se inicializan los distintos objetos y se realiza una llamada al planificador.
 **/
int main(int argc, char *argv[]){
    // el fichero de dominio
    string domainf="";
    // el fichero de problema
    string problemf="";
    // por defecto se activa la comprobaci�n de errores de dominio r�pida
    bool fast = true;
    // nombre del fichero donde se escribir� la salida del planificador en texto plano
    string fout="";
    // nombre del fichero donde se escribir� el plan resultante en formato xml
    string xml_out="";
    // file where the resulting plan is written in json format
    string json_out="";
    // nivel de mensajes que sacar� el planificador por pantalla
    int verbosity = 0;
    // Modulo que usaremos para tomar las decisiones en los puntos de decision
    Selector select;
    // limites en expansion profundiad y tiempo para parar el planificador
    int elimit = 0;
    int dlimit = 0;
    int tlimit = 0;
    // El objeto que calcula el plan resultante
    Plan * plan=0;
    // Esta variable pone al parser en modo de depuraci�n
    //yydebug=1;
    int seed = -1;
    // Estrategia de busqueda (puerto SearchStrategy); por defecto dfs, la
    // busqueda historica, con la que el binario se comporta igual que siempre.
    string search_name = "dfs";

    bool FLAG_TREE = false;

    // ----------------------------------------------------
    // Captura de los par�metros desde la l�nea de �rdenes.
    // ----------------------------------------------------

    // La opci�n que se est� leyendo desde la l�nea de �rdenes
    int siguiente_opcion;

    // Una cadena que lista las opciones cortas v�lidas 
    const char* const op_cortas = "hv::gd:p:o:x:j:s:t" ;

    // El indice a la opcion
    int option_index;

    // Una estructura de varios arrays describiendo las opciones en formato largo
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
        /* Llamamos a la funci�n getopt */
        siguiente_opcion = getopt_long (argc, argv, op_cortas, op_largas, &option_index);

        if (siguiente_opcion == -1)
            break; /* No hay m�s opciones. Rompemos el bucle */

        switch (siguiente_opcion)
        {
            case 'h' : /* -h o --help */
                sintaxis(argv[0]);
                break;

            case 'v' : /* -v o --verbose */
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

            case 't' : /* -t o --tree */
                // print decomposition tree
                FLAG_TREE = true;
                break;

            case 'g' : /* -g o --debug */
                // se activa el modo de depuraci�n
                FLAG_DEBUG = true;
                break;

            case 'd' : /* -d o --domain_file */
                // capturamos el fichero de dominio
                domainf=optarg;
                break;

            case 'p' : /* -p o --problem_file */
                // capturamos el fichero de problema 
                problemf=optarg;
                break;

            case 'o' : /* -p o --outfile */
                // capturamos el fichero de salida 
                fout=optarg;
                break;

            case 'x' : /* -x o --xml_file */
                // capturamos el fichero de salida xml 
                xml_out=optarg;
                break;

            case 'j' : /* -j o --json_file */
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

            case 's' : /* -s o --seed */
                if(optarg){
                    seed = atoi(optarg);
                }
                break;
            case '?' : /* opci�n no valida */
                cerr << "Type `" << argv[0] << " --help' to get the list of available options." << endl;
                exit(EXIT_FAILURE);
                break;

            default : /* Algo m�s? No esperado. Abortamos */
                cerr << "Unexpected argument: -" << (unsigned char) siguiente_opcion << endl;
                cerr << "Type `" << argv[0] << " --help' to get the list of available options." << endl;
                exit(1);
        }
    } 

    // Cualquier otra cosa que quede en la l�nea de �rdenes es un error
    if (optind < argc){
        printf ("non-option ARGV-elements: ");
        while (optind < argc)
            printf ("%s ", argv[optind++]);
        putchar ('\n');
        abort();
    }

    // Resolver la estrategia de busqueda pedida antes de tocar los ficheros:
    // un nombre desconocido se rechaza con la lista de las disponibles.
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

    // Comprobamos que tanto el fichero de dominio como el de problema
    // est�n definidos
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
    // Lanzar el proceso de planificaci�n.
    // ----------------------------------------------------

    // controla si se produjeron errores durante el proceso de planificaci�n
    bool errors = false;
    // La sesion es duena del modelo (dominio, problema y tabla de terminos), del
    // flujo de errores y del estado del planificador. Antes eran variables
    // globales de modulo (interface.cpp / papi.cpp).
    Engine * session = 0;
    try{
        session = new Engine();
        session->setErrorStream(&cerr);
        // este �ndice mantiene un contador de identificadores que van siendo asignados a
        // variables, literales, funciones y constantes.
        session->resetIds();
        // parsear el fichero de dominio y de problema
        session->parse(domainf.c_str(),problemf.c_str(),fast);
        if(session->hasErrors())
            errors = true;
        if(FLAG_DEBUG){
            // inicializar el depurador integrado
            debugger = new Debugger(session);
            if(verbosity == 0)
                verbosity = 2;
        }

        if(!errors){
            // si no se produjeron errores.
            // Se inicializa el algoritmo de planificaci�n
            plan = session->createPlan();

            if(FLAG_DEBUG){
                // Se establece el depurador como objeto que toma el control en los puntos de decisi�n
                plan->setSelector(debugger);
            }
            else {
                // Reglas de decisi�n por defecto 
                plan->setSelector(&select);
            }

            // Configuracion de la busqueda: la estrategia pedida (default dfs,
            // byte-identica a la historica) y los mismos limites y flags de siempre.
            SearchConfig cfg;
            cfg.strategy = search_name;
            cfg.expansions_limit = elimit;
            cfg.depth_limit = dlimit;
            cfg.time_limit = tlimit;
            cfg.verbose = verbosity;
            cfg.tree = FLAG_TREE;
            plan->configureSearch(cfg);
            check_key();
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

    //myinfo=mallinfo();
    //cout << "Memory allocated (bytes): " << myinfo.hblkhd << " Memory chunks occupied: " << myinfo.uordblks << endl;
    exit(EXIT_SUCCESS);    

}
