#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>
#include <chrono>
#include <map>
#include <string>
#include <sstream>
#include <deque>
#include <random>
#include <algorithm>
#include <iomanip>

#include "Operation.h"
#include "SampleDecoder.h"
#include "SSGA.h"
#include "ObjectiveFunction.h"

using namespace std;
using namespace std::chrono;

extern int m, o, t, c;
extern vector<Operation> vetOperacao;

static inline bool progressDebugEnabled()
{
	const char* env = std::getenv("PMSTR_DEBUG_PROGRESS");
	return env != nullptr && env[0] != '\0' && env[0] != '0';
}
// -----------------------------------------------------
unsigned POP_SIZE = 13; // p
unsigned MAX_VOID = 20000; // iterações sem melhoria
double MUT_GENE_PROB = 0.01;
double INTENS_PROB = 0.0; // taxa de intensificação (busca local)
bool TWO_SWAP = false; // swap2
bool INSERTION = false; // insertion
bool TWO_OPT = false; // opt2
// -----------------------------------------------------

unsigned generation = 0;

unsigned nVoid = 0;
vector<vector<Operation>> maquina;

int parseHeaderValue(string line) {
    replace(line.begin(), line.end(), ',', ' ');
    stringstream ss(line);
    ss.imbue(locale("C"));
    string key;
    int value;
    ss >> key >> value;
    return value;
}

int main(int argc, char *argv[]) {
	if (argc < 2 || argv[1] == nullptr || std::string(argv[1]).empty()) {
		std::cerr << "Arquivo de saida nao informado." << std::endl;
		return 1;
	}
	std::string outFile = argv[1];

	ios_base::sync_with_stdio(false);

	if (!std::cin.good()) {
		std::cerr << "Nao foi possivel ler o arquivo de instancia pela entrada padrao." << std::endl;
		return 1;
	}
	std::istream& fin = std::cin;
	fin.imbue(locale("C"));

    string line;

    if (getline(fin, line))
        o = parseHeaderValue(line);
    if (getline(fin, line))
        m = parseHeaderValue(line);
    if (getline(fin, line))
        t = parseHeaderValue(line);
    if (getline(fin, line))
        c = parseHeaderValue(line);
	maquina.assign(m, vector<Operation>());
	vetOperacao.clear();

    getline(fin, line);
    getline(fin, line);

    int i = 0;
    int operacao_global = 0;
    map<int, map<int, int>> controleOp;

    while (getline(fin, line) && !line.empty()) {
        replace(line.begin(), line.end(), ',', ' ');
        stringstream ss(line);
        ss.imbue(locale("C"));

        int idJob, idOp, toolSetId, toolSetSize;
        double releaseTime, processingTime, dueDate;

        ss >> idJob >> idOp >> releaseTime >> processingTime >> dueDate >> toolSetId >> toolSetSize;

        if (ss) {
            Operation op(i, idJob, idOp, toolSetId - 1, toolSetSize, processingTime, dueDate, releaseTime);
            vetOperacao.push_back(op);
            controleOp[idJob][idOp] = 0;
            i++;
        }
    }

	vector<string> argumentos(argv + 1, argv + argc);

	try {
		for (size_t i = 0; i < argumentos.size(); ++i) {
			if (argumentos[i] == "--p") {
				POP_SIZE = static_cast<unsigned>(std::stoi(argumentos[++i]));
			} else if (argumentos[i] == "--pm") {
				MUT_GENE_PROB = std::stod(argumentos[++i]);
			} else if (argumentos[i] == "--ps") {
				INTENS_PROB = std::stod(argumentos[++i]);
			} else if (argumentos[i] == "--ts") {
				TWO_SWAP = std::stoi(argumentos[++i]) != 0;
			} else if (argumentos[i] == "--tp") {
				TWO_OPT = std::stoi(argumentos[++i]) != 0;
			} else if (argumentos[i] == "--is") {
				INSERTION = std::stoi(argumentos[++i]) != 0;
			} else if (argumentos[i] == "--iv") {
				MAX_VOID = static_cast<unsigned>(std::stoi(argumentos[++i]));
			}
		}
	} catch (const std::exception& e) {
		cerr << "argumentos invalidos" << endl << e.what() << endl;
		return 2;
	}

    map<int, double> tempo_final;
    vector<double> tardiness_maq;
	double best = 9e18;
	double initialBest = -1;
	
	auto populacao = o * POP_SIZE;
	unsigned chromosome_size = o;

	high_resolution_clock::time_point t1 = high_resolution_clock::now();

	unsigned RNG_SEED = static_cast<unsigned>(
		chrono::high_resolution_clock::now().time_since_epoch().count()
	);
	
	SampleDecoder decoder;
	SSGA ssga(chromosome_size, populacao, MUT_GENE_PROB, INTENS_PROB, TWO_SWAP, INSERTION, TWO_OPT, 7200.0, RNG_SEED, decoder);

	long teste_geracao = 0;
	high_resolution_clock::time_point t2;
	duration<double> time_span;
	initialBest = ssga.bestFitness();
	best = initialBest;

	generation = 0;

	do {
		++generation;
		double before = ssga.bestFitness();
		ssga.iterateOnce();
		double after = ssga.bestFitness();

		if (after < best) {
			nVoid = 0;
			teste_geracao = generation;
			best = after;
		} else
			++nVoid;

		t2 = high_resolution_clock::now();
		time_span = duration_cast<duration<double>>(t2 - t1);
	} while (nVoid < MAX_VOID && time_span.count() < 7200.0);

	t2 = high_resolution_clock::now();
	time_span = duration_cast<duration<double>>(t2 - t1);
 
	vector<double> ch = ssga.bestChromosome();


	vector<vector<pair<double,unsigned>>> ranking (m, vector<pair<double,unsigned>>());

	for(unsigned i = 0; i < ch.size(); ++i) {
		int mid = (int)floor(ch[i]);
		if (mid < 0 || mid >= m) return INT_MAX;
		ranking[mid].push_back(pair<double,unsigned>(ch[i], i));
	}
	
	for(int i = 0; i < m; ++i)
		sort(ranking[i].begin(), ranking[i].end());

	for(int i = 0; i < m; ++i) {
		for(auto& slaPorra : ranking[i]) {
			maquina[i].push_back(vetOperacao[slaPorra.second]);
		}
	}

	for (int i = 0; i < m; ++i) {
		int maxJob = 0;

		for(Operation op : maquina[i]){
			if(op.idJob > maxJob)
				maxJob = op.idJob;
		}

		vector<vector<pair<int, int>>> controle(maxJob + 1, vector<pair<int, int>>());

		for(int j = 0; j < static_cast<int>(maquina[i].size()); ++j) {
			controle[maquina[i][j].idJob].push_back(pair<int, int>(maquina[i][j].idOp, j));
		}
		
		for(auto& slaPorra : controle)
			sort(slaPorra.begin(), slaPorra.end());

		for(int j = 0; j <= maxJob; ++j) {
			vector<int> lugar;
			vector<Operation> banco;
			for(auto& slaPorra : controle[j]) {
				lugar.push_back(slaPorra.second);
				banco.push_back(maquina[i][slaPorra.second]);
			}
			sort(lugar.begin(), lugar.end());
			for(int k = 0; k < lugar.size(); ++k) {
				maquina[i][lugar[k]] = banco[k];
			}
		}
	}

	cout << best <<endl;

	return 0;
}
