#ifdef NDEBUG
#undef NDEBUG
#endif
#include "statistics.h"
#include <cassert>
#include <iostream>
static Task mk(int id,int pr,bool st,const char* d){Task t;t.id=id;t.priority=pr;t.status=st;t.deadline=d;return t;}
int main(){
    auto e=calculateStatistics({}, "2026-12-03");
    assert(e.totalTasks==0 && e.completionPercentage==0.0);            // пустой список
    std::vector<Task> v={mk(1,1,true,"2026-01-01"),mk(2,2,false,"2026-12-02"),
                         mk(3,3,false,"2026-12-03"),mk(4,5,false,"2027-01-01")};
    auto s=calculateStatistics(v,"2026-12-03");
    assert(s.totalTasks==4 && s.completedTasks==1 && s.pendingTasks==3);
    assert(s.overdueTasks==1);                                         // дедлайн «сегодня» не просрочен
    assert(s.completionPercentage==25.0);
    assert(s.priorityDistribution[0]==1&&s.priorityDistribution[1]==1&&s.priorityDistribution[2]==1
           &&s.priorityDistribution[3]==0&&s.priorityDistribution[4]==1);
    std::vector<Task> all; for(int p=1;p<=5;++p) all.push_back(mk(p,p,true,"2026-01-01"));
    assert(calculateStatistics(all,"2026-12-03").completionPercentage==100.0);
    std::cout<<"statistics_test: OK\n";
}
