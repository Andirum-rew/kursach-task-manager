#ifdef NDEBUG
#undef NDEBUG
#endif
#include "bst.h"
#include <cassert>
#include <iostream>
static Task mk(int id,int pr){Task t;t.id=id;t.priority=pr;t.name="t";return t;}
static void run(TaskBST::KeyMode m){
    TaskBST b(m); Task t;
    assert(b.getAllSorted().empty() && !b.find(1,t) && !b.remove(1)); // пустое дерево
    assert(b.insert(mk(50,3))); assert(!b.insert(mk(50,1)));          // дубликат ID
    int ids[]={30,70,20,40,60,80}; int prs[]={2,5,1,4,2,3};
    for(int i=0;i<6;++i) assert(b.insert(mk(ids[i],prs[i])));
    assert(b.size()==7 && b.find(60,t) && t.priority==2);
    auto top=b.getTopNByPriority(3);                                   // приоритеты 1,2,2 ; id 20,30,60
    assert(top.size()==3 && top[0].id==20 && top[1].id==30 && top[2].id==60);
    assert(b.getTopNByPriority(100).size()==7 && b.getTopNByPriority(0).empty());
    assert(b.remove(20));              // лист
    assert(b.remove(30));              // у 30 остался один потомок (40)
    assert(b.remove(70));              // два потомка
    assert(b.remove(50));              // корень
    assert(b.size()==3 && !b.find(50,t) && b.find(40,t) && b.find(60,t) && b.find(80,t));
    auto all=b.getAllSorted(); assert(all.size()==3);
    std::vector<Task> v={mk(1,5),mk(2,1)}; b.rebuild(v);
    assert(b.size()==2 && b.getTopNByPriority(1)[0].id==2);
    b.clear(); assert(b.size()==0);
}
int main(){
    run(TaskBST::KeyMode::ById); run(TaskBST::KeyMode::ByPriority);
    TaskBST b; for(int i=1;i<=3;++i) b.insert(mk(i,1));
    auto s=b.getAllSorted(); assert(s[0].id==1&&s[2].id==3);          // порядок по ID
    std::cout<<"bst_test: OK\n";
}
