// Histogram of canonical top-level keys, not an NDJSON validator.
#include <iostream>
#include <string>
#include <string_view>

int main(){
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    constexpr std::string_view keys[]{"app","forallE","const","in","bvar","il","ie","other"};
    unsigned long long bins[8]{}, lam=0, sort=0;
    std::string line;
    while (std::getline(std::cin,line)){
        std::string_view s=line;
        size_t index=7;
        if(s.starts_with("{\"")){
            auto k=s.substr(2,s.find('"',2)-2);
            for(size_t i=0;i<7;++i) if(k==keys[i]){index=i;break;}
            if(index==6){
                if(s.find(",\"lam\":")!=s.npos){++lam;continue;}
                if(s.find(",\"sort\":")!=s.npos){++sort;continue;}
            }
        }
        ++bins[index];
    }
    if(std::cin.bad()) return 1;
    for(size_t i=0;i<8;++i) std::cout<<keys[i]<<'\t'<<bins[i]<<'\n';
    std::cout<<"lam\t"<<lam<<"\nsort\t"<<sort<<'\n';
}
