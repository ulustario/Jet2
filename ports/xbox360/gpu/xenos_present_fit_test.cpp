#include "xenos_present_fit.hpp"
using namespace jet2::xbox360::graphics;
constexpr bool test() {
    FitExtent e{};
    if(!fit_display_extent(640,480,1280,720,e)||e.width!=960||e.height!=720)return false;
    if(!fit_display_extent(1280,720,1280,720,e)||e.width!=1280||e.height!=720)return false;
    if(!fit_display_extent(1920,1080,1280,720,e)||e.width!=1280||e.height!=720)return false;
    if(!fit_display_extent(480,640,1280,720,e)||e.width!=540||e.height!=720)return false;
    if(!fit_display_extent(4,3,7,5,e)||e.width!=7||e.height!=5)return false;
    if(fit_display_extent(1921,1080,1280,720,e)||fit_display_extent(640,480,1280,1081,e)||
       fit_display_extent(0,480,1280,720,e))return false;
    return true;
}
static_assert(test(),"physical display fit");
int main(){return test()?0:1;}
