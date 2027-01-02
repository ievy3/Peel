// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise another layout without exposing a test renderer in the application.
#include <assert.h>
#include <string.h>
#include "renderer-ui.h"
static const struct DisplayPage pages[]={
    {2,{5,2}}, {1,{7}}, {2,{8,9}}, {1,{10}}
};
static struct RendererUI fixture={"Test",pages,1,0,{"A","B","C","D"}};
#define display_renderer() (&fixture)
#include "card.h"

int main(void) {
    // Vert+ works on both renderers. A row in neither list, or in both, is not OpenGL only.
    assert(renderer_has_row(0,DISPLAY_VERT) && renderer_has_row(1,DISPLAY_VERT) && !opengl_only_row(DISPLAY_VERT));
    const int only[]={24,25,27,28,30,DISPLAY_LOOKAHEAD};
    for(unsigned i=0;i<sizeof only/sizeof *only;i++) assert(opengl_only_row(only[i]));
    assert(!opengl_only_row(10) && !opengl_only_row(29) && !opengl_only_row(DISPLAY_VK_DRIVER) && !opengl_only_row(0));
    assert(card_fallback()==PAGE_PAUSE);
    for(int n=0;n<=3;n++) {
        fixture.page_count=1+n;
        assert(card_count(PAGE_QUICK)==6 && card_action(PAGE_QUICK,5)==DISPLAY_ADVICE);
        assert(card_count(PAGE_VIDEO)==2+(n>0));
        assert(card_action(PAGE_VIDEO,2)==(n?DISPLAY_MORE:DISPLAY_NONE));
        assert(card_advanced_entry()==(n?PAGE_DETAIL:PAGE_VIDEO));
        assert(card_key(PAGE_VIDEO,0)==6 && card_key(PAGE_VIDEO,1)==2);
        assert(!strcmp(display_action_help(DISPLAY_MORE,2),"C"));
        assert(!display_page(DISPLAY_DETAIL+n) && !card_count(PAGE_DETAIL+n));
        for(int i=0;i<n;i++) {
            int page=PAGE_DETAIL+i;
            assert(card_tab_id(page)==PAGE_VIDEO);
            assert(card_section(page)==i+1 && display_has_pager(i+1)==(n>1));
            assert(card_next_advanced(page,1)==PAGE_DETAIL+(i+1)%n);
            assert(card_next_advanced(page,-1)==PAGE_DETAIL+(i+n-1)%n);
            for(int j=0;j<pages[i+1].count;j++)
                assert(display_group_for_row(pages[i+1].ids[j])==card_group(page));
        }
    }
    puts("PASS alternate renderer layout, zero to three advanced pages and no legacy fallback");
}
