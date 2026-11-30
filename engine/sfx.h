#ifndef SFX_H
#define SFX_H

void sfx_init(void);
void sfx_shutdown(void);
void sfx_update(float dt);
void sfx_beep(int contact);
void sfx_lock(void);
void sfx_splash(void);
void sfx_jump(void);

#endif
