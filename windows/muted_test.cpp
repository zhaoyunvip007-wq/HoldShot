#include "muted.h"
#include <sstream>
#include <cassert>
#include <iostream>

static std::string box(std::string type,std::string body){
    std::string size(4,0);
    assert(body.size()<248);
    size[3]=char(body.size()+8);
    return size+type+body;
}
int main(){
    auto track=[](std::string kind){
        return box("trak",box("mdia",box("hdlr",std::string(8,0)+kind)));
    };
    auto v=track("vide"),a=track("soun");
    for(auto tracks:{v+a,a+v}){
        auto original=box("mdat","sample data")+box("moov",tracks);
        std::stringstream f(original);
        assert(videoOnly(f));
        original.replace(original.find(a)+4,4,"free");
        assert(f.str()==original);
        assert(!videoOnly(f));
    }
    for(auto unsupported:{box("moov",v),box("moov",a),box("moof","")+box("moov",v+a),
                          box("moov",v+a).substr(0,45),std::string(24,char(255))}){
        std::stringstream f(unsupported);
        assert(!videoOnly(f)&&f.str()==unsupported);
    }
    std::cout<<"Silent MP4 track and offset checks passed\n";
}
