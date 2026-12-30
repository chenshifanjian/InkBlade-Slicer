// SPDX-License-Identifier: AGPL-3.0-only
#include "MakerHandoff.hpp"
#include <cassert>
#include <iostream>
using namespace Slic3r::GUI::Maker;
int main() {
    const std::string cn="https://makerworld.com.cn", global="https://makerworld.com";
    const std::string page=cn+"/zh/studio/webview?modelid=123";
    const std::string link="https://makerworld.bblmw.cn/models/a.3mf?part=2%2B4&plate=3";
    assert(catalog(cn,page) && catalog(global,global+"/zh/studio/webview/search?keyword=x"));
    assert(!catalog(cn,global+"/zh/studio/webview") && !catalog(cn,cn+"/zh/studio/webview-extra"));
    assert(!catalog(cn,cn+".other.invalid/zh/studio/webview"));
    assert(download_url(link) && download_url("https://makerworld.com.cn/api/download?id=1"));
    for(auto bad : {"http://makerworld.com/1.3mf", "https://makerworld.com:1200/a", "https://makerworld.com@other.invalid/1.3mf", "https://bblmw.cn.other.invalid/a", "https://notbblmw.cn/a", "https://bblmw.cn\\@other.invalid/a", "file:///tmp/model.3mf", "https://makerworld.com/\nwrong", "https://makerworld.com.cn/api/sign-in/ticket?to=test"}) assert(!download_url(bad));
    Request pending;
    assert(!pending.take(page,10));
    assert(pending.begin(page,10)); assert(!pending.begin(page,15));
    assert(pending.take(page,20)); assert(!pending.take(page,21));
    assert(pending.begin(page,30)); assert(!pending.take(page+"4",31));
    assert(pending.begin(page,40)); assert(!pending.take(page,40000));
    assert(pending.begin(page,50000)); pending.reset();assert(!pending.take(page,50001));
    assert(sign_in(true,false,"a+b/c=&%")==cn+"/api/sign-in/ticket?to=https%3A%2F%2Fmakerworld.com.cn%2Fzh%2Fstudio%2Fwebview&ticket=a%2Bb%2Fc%3D%26%25");
    assert(sign_in(false,true,"one")==global+"/api/sign-in/ticket?to=https%3A%2F%2Fmakerworld.com%2Fzh%2Fmakerlab&ticket=one");
    assert(sign_in(false,true,"").empty() && sign_in(true,true,"a\nb").empty());
    assert(same_owner("A","A") && !same_owner("A","B") && !same_owner("", ""));
    std::cout<<"PASS: catalog, trusted transfer, single-use request, expiry, account change, regional ticket encoding\n";
}
