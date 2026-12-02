#ifndef ZS_KEY_POLICY_H
#define ZS_KEY_POLICY_H
#include <stdint.h>
typedef struct {int m_owned,alt_owned,alt_combo;uint32_t alt_since;} ZS_KeyState;
// event: 1=down, 2=up, 3=lost focus; key: Windows VK. No OS or game access.
static int zs_key_action_for(ZS_KeyState *s,int event,int key,int repeat,int active,int blocked,int modifiers,uint32_t now,int menu_key,int interact_key) {
 if(event==3 || !active){*s=(ZS_KeyState){0};return 0;}
 if(event==1 && s->alt_owned && key!=interact_key && key!=87 && key!=65 && key!=83 && key!=68) s->alt_combo=1;
 if(event==1 && s->alt_owned && interact_key==18 && key>='1' && key<='3' && !repeat && !blocked && !modifiers)
  return key-'1'+3;
 if(key==menu_key) {
  if(event==1 && !repeat && !blocked && !modifiers) {s->m_owned=1;return 1;}
  if(event==2) s->m_owned=0;
 }
 if(key==interact_key) {
  if(event==1 && !repeat) {s->alt_owned=!blocked && !modifiers;s->alt_combo=0;s->alt_since=now;}
  if(event==2) {int fire=s->alt_owned&&!s->alt_combo&&!blocked&&!modifiers&&(uint32_t)(now-s->alt_since)<450; s->alt_owned=0;s->alt_combo=0;return fire?2:0;}
 }
 return 0;
}
static int zs_key_action(ZS_KeyState *s,int event,int key,int repeat,int active,int blocked,int modifiers,uint32_t now) {
 return zs_key_action_for(s,event,key,repeat,active,blocked,modifiers,now,77,18);
}
#endif
