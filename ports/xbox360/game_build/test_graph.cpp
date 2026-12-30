// Esercita GraphSearch originale senza avviare il motore grafico.
// Le dipendenze esterne qui sotto sono fixture solo per il test, non per il gioco.
#include "GraphSearch.hpp"
#include <cstdlib>
#include <cstring>

// g_scratchPad proviene ora dalla vera unità dati JSRF/data_00231D40.cpp.
// Il test non deve percorrere il caso matrice: finché il backend matematico
// non viene collegato, qualsiasi suo utilizzo è un fallimento reale.
 #ifndef JET2_REAL_MATH
void PushMatrix() { std::abort(); }
void PopMatrix() { std::abort(); }
void LoadMatrix(float*) { std::abort(); }
void TransformVertex(float*, float*) { std::abort(); }
float vDistSquared(D3DVECTOR* u, D3DVECTOR* v) {
    const float x = u->x - v->x, y = u->y - v->y, z = u->z - v->z;
    return x*x + y*y + z*z;
}
#endif

#ifndef JET2_CORE_HOST
static_assert(sizeof(GraphLink) == 0x10 && sizeof(GraphNode) == 0x2c, "ABI GraphNode");
static_assert(sizeof(BoxGraph) == 0xc && sizeof(GraphCost) == 8, "ABI BoxGraph");
static_assert(sizeof(RouteStep) == 0x10 && sizeof(GraphSearch) == 0x1c, "ABI ricerca");
#endif
static_assert(sizeof(ScratchPad) == 0x20000, "Dimensione scratch originale");
static void make_box(GraphNode& node, float x, GraphLink* links, UINT count) {
    node = {{x-1,-1,-1},{x+1,1,1},{x,0,0},count,links};
}
int test_graph() {
    GraphSearch search;
    float p[3] = {0,0,0};
    if (search.FindContainingBox(p) != static_cast<UINT>(-1)) return 1;
    GraphNode nodes[3]{};
    // Percorso reversibile 0 -> 1 -> 2, necessario per le porte di ritorno.
    GraphLink links0[] = {{1,{1,0,0}}};
    GraphLink links1[] = {{0,{1,0,0}},{2,{3,0,0}}};
    GraphLink links2[] = {{1,{3,0,0}}};
    make_box(nodes[0],0,links0,1);
    make_box(nodes[1],2,links1,2);
    make_box(nodes[2],4,links2,1);
    BoxGraph graph{3,nodes,nullptr};
    search.graph = &graph;
    if (search.FindContainingBox(p) != 0) return 2;
    p[0] = 1;
    if (search.FindContainingBox(p) != 1) return 3;
    p[0] = 5;
    if (search.FindContainingBox(p) != static_cast<UINT>(-1)) return 4;
    RouteStep route[4]{};
    for (unsigned i=0; i<4; ++i) route[i].next=&route[(i+1)%4];
    search.FindRoute(route,0,2);
    if (route[0].node != 1 || route[0].kind != 1 || route[0].point != &links1[0].point) return 5;
    if (route[1].node != 2 || route[1].kind != 1 || route[1].point != &links2[0].point) return 6;
    if (route[2].node != 2 || route[2].kind != 0 || route[2].point != &nodes[2].center) return 7;
    if (route[3].node != -1 || route[3].kind != 4) return 8;
    if (search.costs[2].cost != 8.0f) return 9;
#ifdef JET2_REAL_MATH
    // Setup dei dati dello stack nel test senza chiamare un allocatore finto.
    extern float** g_lplpCurrentMatrix;
    float** previous = g_lplpCurrentMatrix;
    alignas(16) float stack[4][16]{};
    float* top=stack[1];
    g_lplpCurrentMatrix=&top;
    IdentityMatrix();
    alignas(16) float transform[16]={1,0,0,0,0,1,0,0,0,0,1,0,-2,0,0,1};
    graph.matrix=transform;
    p[0]=2;
    const UINT transformed = search.FindContainingBox(p);
    const bool restored = top==stack[1] && top[0]==1 && top[12]==0;
    graph.matrix=nullptr;
    g_lplpCurrentMatrix=previous;
    if (transformed!=0 || !restored) return 11;
#endif
    // Rimuovere il collegamento iniziale: la ricerca deve chiudere senza un percorso.
    nodes[0].linkCount=0;
    search.FindRoute(route,0,2);
    if (route[0].node != 0 || route[0].kind != 0 || route[1].node != -1 || route[1].kind != 4) return 10;
    return 0;
}
