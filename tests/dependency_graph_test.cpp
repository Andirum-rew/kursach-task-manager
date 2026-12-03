#ifdef NDEBUG
#undef NDEBUG
#endif
#include "dependency_graph.h"
#include <cassert>
#include <iostream>
static int pos(const std::vector<int>& v, int x){for(size_t i=0;i<v.size();++i)if(v[i]==x)return (int)i;return -1;}
int main() {
    std::string e; std::vector<int> r;
    DependencyGraph g;
    assert(g.topologicalSort(r, e) && r.empty());           // пустой граф
    assert(!g.hasCycle());
    assert(g.addTask(1)); assert(!g.addTask(1));            // дубликат вершины
    assert(g.topologicalSort(r, e) && r.size()==1);         // одна вершина
    for (int i=2;i<=4;++i) g.addTask(i);
    assert(g.addDependency(1,2,e)); assert(g.addDependency(1,3,e));
    assert(g.addDependency(2,4,e)); assert(g.addDependency(3,4,e));
    assert(!g.addDependency(1,1,e));                        // петля
    assert(!g.addDependency(1,2,e));                        // дубликат ребра
    assert(!g.addDependency(1,99,e));                       // нет вершины
    assert(!g.addDependency(4,1,e));                        // цикл
    assert(!g.hasCycle());
    assert(g.topologicalSort(r, e) && r.size()==4);
    assert(pos(r,1)<pos(r,2) && pos(r,1)<pos(r,3) && pos(r,2)<pos(r,4) && pos(r,3)<pos(r,4));
    assert(g.getSuccessors(1).size()==2 && g.getPredecessors(4).size()==2);
    assert(g.removeDependency(1,2,e)); assert(!g.removeDependency(1,2,e));
    assert(g.hasDependencies(1) && g.hasDependencies(4) && !g.hasDependencies(99));
    assert(g.removeTask(4)); assert(g.getSuccessors(3).empty()); assert(!g.removeTask(4));
    // цепочка 3->5->7 из задания
    DependencyGraph c; c.addTask(3); c.addTask(5); c.addTask(7);
    c.addDependency(3,5,e); c.addDependency(5,7,e);
    assert(c.topologicalSort(r,e) && r==std::vector<int>({3,5,7}));
    // рекомендованный порядок с приоритетами: 1->3, 2 независима
    DependencyGraph p; p.addTask(1); p.addTask(2); p.addTask(3); p.addDependency(1,3,e);
    std::vector<Task> ts(3); ts[0].id=1;ts[0].priority=3; ts[1].id=2;ts[1].priority=1; ts[2].id=3;ts[2].priority=1;
    assert(p.recommendedOrder(ts,r,e) && r==std::vector<int>({2,1,3}));
    ts[0].status=true;                                      // выполненная пропускается
    assert(p.recommendedOrder(ts,r,e) && r==std::vector<int>({2,3}));
    DependencyGraph lone; lone.addTask(9); assert(!lone.hasDependencies(9));
    std::cout << "dependency_graph_test: OK\n";
}
