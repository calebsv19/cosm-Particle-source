#define _POSIX_C_SOURCE 200809L
#include "attachment.h"
#include "vk_renderer.h"
#include <SDL2/SDL_vulkan.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
static void click(PsAttachment *a,unsigned button){
    SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[button].bounds.x+20;e.button.y=(int)a->buttons[button].bounds.y+15;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);
}
static int window_step(SDL_Window *window,int stage){
    if(stage==8)SDL_SetWindowSize(window,1080,720);
    if(stage==12)SDL_SetWindowSize(window,1240,800);
    if(stage==16)SDL_HideWindow(window);
    if(stage==18)SDL_ShowWindow(window);
    if(stage==22)SDL_MinimizeWindow(window);
    if(stage==24)SDL_RestoreWindow(window);
    if(stage==28){SDL_Event e={0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F11;if(kit_ui_window_fullscreen_key_sdl(window,&e)<0)return 0;}
    if(stage==32){SDL_Event e={0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_F11;if(kit_ui_window_fullscreen_key_sdl(window,&e)<0)return 0;}
    return 1;
}
static int smoke_step(PsAttachment *a,SDL_Window *window,VkRenderer *renderer,int stage,const char **argv){
    if(stage==2){char identity[65];strcpy(identity,a->viewer.snapshot->provenance.artifact_id);
        if(!ps_attachment_open(a,argv[4])||strcmp(identity,a->viewer.snapshot->provenance.artifact_id))return 0;
        if(ps_attachment_open(a,argv[3])||a->viewer.snapshot->clock.running)return 0;
        if(ps_attachment_open(a,argv[1]))return 0;
    }
    if(stage==4){click(a,1);if(a->viewer.sample!=a->viewer.snapshot->clock.completed_steps+1-a->viewer.snapshot->clock.count)return 0;click(a,4);click(a,6);}
    if(stage==6){SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=100;e.button.y=140;ps_attachment_event(a,&e);e.type=SDL_MOUSEMOTION;e.motion.x=120;e.motion.y=150;e.motion.xrel=20;e.motion.yrel=10;double old=a->viewer.camera.orientation.azimuth_rad;ps_attachment_event(a,&e);if(a->viewer.camera.orientation.azimuth_rad==old)return 0;e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);click(a,0);}
    if(!window_step(window,stage))return 0;
    if(stage==38){click(a,0);if(vk_renderer_request_capture(renderer,argv[5])!=VK_SUCCESS)return 0;}
    return 1;
}
int ps_p7d_smoke_step(PsAttachment *,int,const char *);
int ps_p6d_smoke_step(PsAttachment *,int,const char *);
int ps_p5d_smoke_step(PsAttachment *,int,const char *);
int ps_qualification_smoke(PsAttachment *,int);
int ps_contact_smoke_step(PsAttachment *,int,const char *);
int ps_workbench_smoke_step(PsAttachment *,int,const char *);
int ps_basic_smoke(PsAttachment *,char [64]);
int main(int argc,char **argv){
    int basic_smoke=argc==3&&!strcmp(argv[1],"--basic-smoke");
    int recording_smoke=argc==3&&!strcmp(argv[1],"--recording-smoke");
    int workspace_smoke=argc==3&&!strcmp(argv[1],"--workspace-smoke");
    int workspace=argc==1||(argc==2&&(!strcmp(argv[1],"--workspace")||argv[1][0]!='-'))||workspace_smoke||recording_smoke||basic_smoke;
    int rolling=argc>1&&(!strcmp(argv[1],"--rolling-experiment")||!strcmp(argv[1],"--rolling-smoke"));
    int bounce=argc>1&&(!strcmp(argv[1],"--bounce-experiment")||!strcmp(argv[1],"--bounce-smoke"));
    int bead_smoke=argc==3&&(!strcmp(argv[1],"--bead-smoke")||!strcmp(argv[1],"--bounce-smoke")||!strcmp(argv[1],"--rolling-smoke"));
    int bead=!workspace&&((argc==2&&!strcmp(argv[1],"--bead-experiment"))||bead_smoke||bounce||rolling);
    int qualification=argc==4&&!strcmp(argv[1],"--qualification-smoke");
    const char *qualification_capture=qualification?argv[3]:NULL;
    int p7d=argc==3&&!strcmp(argv[1],"--p7d-smoke");
    int p6d=argc==3&&!strcmp(argv[1],"--p6d-smoke");
    int p5d=argc==3&&!strcmp(argv[1],"--p5d-smoke");
    int contact_smoke=argc==3&&!strcmp(argv[1],"--contact-smoke");
    int interactive_smoke=argc==3&&!strcmp(argv[1],"--workbench-smoke");
    int smoke=argc==6&&!strcmp(argv[2],"--smoke");
    if(argc!=1&&argc!=2&&!smoke&&!interactive_smoke&&!contact_smoke&&!p5d&&!qualification&&!p6d&&!p7d&&!bead_smoke&&!workspace_smoke&&!recording_smoke&&!basic_smoke){fprintf(stderr,"Usage: particle_sim_viewer [ABS_RESULT_OR_CHECKPOINT] | RESULT --smoke CHECKPOINT INVALID CAPTURE.bmp\n");return 2;}
    if(workspace_smoke&&access(argv[2],F_OK)==0)return 2;
    if(bead_smoke&&access(argv[2],F_OK)==0)return 2;
    if(qualification&&access(qualification_capture,F_OK)==0)return 2;
    if((interactive_smoke||contact_smoke||p5d||p6d||p7d)&&access(argv[2],F_OK)==0)return 2;
    if(smoke&&access(argv[5],F_OK)==0){fprintf(stderr,"Refusing existing smoke capture\n");return 2;}
    int exit_code=1,renderer_ready=0,render_ready=0;SDL_Window *window=NULL;VkRenderer renderer;KitRenderContext render;
    PsAttachment *a=calloc(1,sizeof(*a));KitRenderCommand *commands=calloc(PS_UI_COMMANDS,sizeof(*commands));if(!a||!commands)goto cleanup;
    if(SDL_Init(SDL_INIT_VIDEO)!=0){fprintf(stderr,"SDL: %s\n",SDL_GetError());goto cleanup;}
    char *base=SDL_GetBasePath();if(base){char shaders[PS_PATH_BYTES];snprintf(shaders,sizeof(shaders),"%sshared/vk_renderer",base);SDL_setenv("VK_RENDERER_SHADER_ROOT",shaders,0);SDL_free(base);}
    Uint32 flags=SDL_WINDOW_VULKAN|SDL_WINDOW_RESIZABLE;if(!getenv("PS_UI_1X"))flags|=SDL_WINDOW_ALLOW_HIGHDPI;
    const char *title = recording_smoke ? "Particle - Recording" :
                        smoke ? "Particle - Read-only Viewer" :
                        workspace ? "Particle - Experiment workspace" :
                        "Particle - Interactive workbench";
    window=SDL_CreateWindow(title,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1240,smoke?800:900,flags);if(!window){fprintf(stderr,"window: %s\n",SDL_GetError());goto cleanup;}
    printf("PROFILE window_title=%s\n",SDL_GetWindowTitle(window));fflush(stdout);
    SDL_SetWindowMinimumSize(window,smoke?960:1100,smoke?600:760);SDL_EventState(SDL_DROPFILE,SDL_ENABLE);
    VkRendererConfig config;vk_renderer_config_set_defaults(&config);config.enable_validation=VK_TRUE;
    if(vk_renderer_init(&renderer,window,&config)!=VK_SUCCESS){fprintf(stderr,"Vulkan renderer initialization failed\n");goto cleanup;}renderer_ready=1;
    if(kit_render_context_init(&render,KIT_RENDER_BACKEND_VULKAN,CORE_THEME_PRESET_DAW_DEFAULT,CORE_FONT_PRESET_DAW_DEFAULT).code!=CORE_OK)goto cleanup;render_ready=1;
    if(kit_render_attach_external_backend(&render,&renderer).code!=CORE_OK||kit_ui_context_init(&a->ui,&render).code!=CORE_OK)goto cleanup;
    (void)kit_render_set_text_zoom_step(&render,2);if(!ps_attachment_layout(a,1240,800))goto cleanup;
    if(!smoke){a->workbench=calloc(1,sizeof(*a->workbench));if(!a->workbench||!ps_workbench_init(a->workbench,&a->viewer)||!ps_form_ui_init(a)||!ps_workbench_apply(a->workbench,0))goto cleanup;}
    if(a->workbench){const char *corpus=getenv("PARTICLE_SIM_CORPUS_ROOT");if(corpus&&!ps_workbench_corpus_root(a->workbench,corpus))goto cleanup;const char *dynamic=getenv("PARTICLE_SIM_DYNAMIC_CORPUS_ROOT");if(dynamic&&!ps_workbench_dynamic_root(a->workbench,dynamic))goto cleanup;const char *frictional=getenv("PARTICLE_SIM_FRICTIONAL_CORPUS_ROOT");if(frictional&&!ps_workbench_frictional_root(a->workbench,frictional))goto cleanup;}
    if(argc>1&&!workspace&&!bead&&!interactive_smoke&&!contact_smoke&&!p5d&&!p6d&&!p7d&&ps_attachment_open(a,qualification?argv[2]:argv[1])){fprintf(stderr,"Open: %s\n",a->notice);if(smoke||qualification)goto cleanup;}
    if(!ps_attachment_layout(a,1240,smoke?800:900))goto cleanup;
    if(bead){a->bead_mode=1;a->form.show_draft=0;if(!ps_bead_load_case(a->workbench,&a->bead_run,rolling?2:(unsigned)bounce)||!ps_attachment_layout(a,1240,900))goto cleanup;ps_bead_view_fit(a);}
    if(workspace){a->workspace_mode=1;a->bead_mode=0;ps_workspace_init(a);a->form.show_draft=0;
        if(!ps_attachment_layout(a,1440,900))goto cleanup;SDL_SetWindowSize(window,1440,900);
        if(argc==2&&argv[1][0]!='-'){if(ps_attachment_open(a,argv[1]))goto cleanup;}else if(a->workspace.items[65].entry){if(!ps_library_open(a,65,0))goto cleanup;}else ps_workspace_fit(a);
    }
    if(argc==1){printf("PROFILE normal_startup selected=%u paused=%d steps=%llu\n",a->workspace.selected,!a->workspace.active,(unsigned long long)a->workbench->session->clock.completed_steps);fflush(stdout);}
    Uint64 last_time=SDL_GetPerformanceCounter();
    int running=1,stage=0,dirty=1,recoveries=0,frames=0,bead_finish=0,bead_capture=0;double max_frame_ms=0;
    uint64_t qualification_ticks=qualification?a->workbench->session->clock.now.ticks:0;
    while(running){
        if(smoke&&!smoke_step(a,window,&renderer,stage, (const char **)argv)){fprintf(stderr,"smoke stage %d failed\n",stage);goto cleanup;}
        if(interactive_smoke&&!ps_workbench_smoke_step(a,stage,argv[2])){fprintf(stderr,"workbench smoke stage %d failed: %s\n",stage,a->workbench->notice);goto cleanup;}
        if(p7d&&!ps_p7d_smoke_step(a,stage,argv[2])){fprintf(stderr,"P7d smoke stage %d failed: %s\n",stage,a->workbench->notice);goto cleanup;}
        if(p6d&&!ps_p6d_smoke_step(a,stage,argv[2])){fprintf(stderr,"P6d smoke stage %d failed: %s\n",stage,a->workbench->notice);goto cleanup;}
        if(p5d&&!ps_p5d_smoke_step(a,stage,argv[2])){fprintf(stderr,"P5d smoke stage %d failed: %s\n",stage,a->workbench->notice);goto cleanup;}
        if(contact_smoke&&!ps_contact_smoke_step(a,stage,argv[2])){fprintf(stderr,"contact smoke stage %d failed: %s\n",stage,a->workbench->notice);goto cleanup;}
        if((interactive_smoke||contact_smoke||p5d||p6d||p7d)&&!window_step(window,stage))goto cleanup;
        if((interactive_smoke||contact_smoke||p5d||p6d||p7d)&&stage==26){char draft_capture[PS_PATH_BYTES];int n=snprintf(draft_capture,sizeof(draft_capture),"%s.draft.bmp",argv[2]);if(n<0||n>=(int)sizeof(draft_capture)||access(draft_capture,F_OK)==0||vk_renderer_request_capture(&renderer,draft_capture)!=VK_SUCCESS)goto cleanup;}
        if((interactive_smoke||contact_smoke||p5d||p6d||p7d)&&stage==38&&vk_renderer_request_capture(&renderer,argv[2])!=VK_SUCCESS)goto cleanup;
        if(qualification&&(!ps_qualification_smoke(a,stage)||!window_step(window,stage)))goto cleanup;
        if((p6d||p7d)&&stage==31){char refusal[PS_PATH_BYTES];int n=snprintf(refusal,sizeof(refusal),"%s.refusal.bmp",argv[2]);if(n<0||n>=(int)sizeof(refusal)||access(refusal,F_OK)==0||vk_renderer_request_capture(&renderer,refusal)!=VK_SUCCESS)goto cleanup;}
        if(qualification&&stage==38&&vk_renderer_request_capture(&renderer,qualification_capture)!=VK_SUCCESS)goto cleanup;
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_QUIT)running=0;
            if(event.type==SDL_DROPFILE){if(a->workspace_mode&&strlen(event.drop.file)>4&&!strcmp(event.drop.file+strlen(event.drop.file)-4,".psr")){(void)ps_attachment_open(a,event.drop.file);SDL_free(event.drop.file);(void)ps_attachment_layout(a,a->width,a->height);continue;}if(a->workspace_mode){(void)ps_workspace_pause(a);if(a->workbench->draft_dirty){strcpy(a->workbench->notice,"Apply or discard parameter edits before dropping a file.");SDL_free(event.drop.file);continue;}}if(a->bead_mode){(void)ps_bead_pause(a->workbench,&a->bead_run);a->bead_mode=0;}(void)ps_attachment_open(a,event.drop.file);SDL_free(event.drop.file);(void)ps_attachment_layout(a,a->width,a->height);}
            if(event.type==SDL_KEYDOWN&&(event.key.keysym.sym==SDLK_q)&&(event.key.keysym.mod&(KMOD_GUI|KMOD_CTRL)))running=0;
            (void)kit_ui_window_fullscreen_key_sdl(window,&event);ps_attachment_event(a,&event);dirty=1;
        }
        Uint64 now_time=SDL_GetPerformanceCounter();
        uint64_t elapsed_us=(uint64_t)(1000000.0*(double)(now_time-last_time)/SDL_GetPerformanceFrequency());last_time=now_time;
        if(a->workspace_mode&&ps_workspace_pump(a,elapsed_us)){ps_workspace_follow(a);dirty=1;}
        if(recording_smoke){char tag[64];int result=ps_recording_smoke(a,argv[2],tag);if(result<0){fprintf(stderr,"recording smoke failed: %s\n",a->workbench->notice);goto cleanup;}if(tag[0]){char capture[PS_PATH_BYTES];snprintf(capture,sizeof(capture),"%s-%s.bmp",argv[2],tag);if(access(capture,F_OK)==0||vk_renderer_request_capture(&renderer,capture)!=VK_SUCCESS)goto cleanup;}if(result){printf("PASS whole-run recording native: %d frames logical %dx%d drawable %dx%d validation=%d\n",frames,a->window.logical_width,a->window.logical_height,a->window.drawable_width,a->window.drawable_height,renderer.context.device->validation_enabled);running=0;}if(++stage>6000)goto cleanup;dirty=1;}
        if(basic_smoke){char tag[64];int result=ps_basic_smoke(a,tag);if(result<0){fprintf(stderr,"basic smoke failed: %s\n",a->workbench->notice);goto cleanup;}if(tag[0]){char capture[PS_PATH_BYTES];snprintf(capture,sizeof(capture),"%s-%s.bmp",argv[2],tag);if(access(capture,F_OK)==0||vk_renderer_request_capture(&renderer,capture)!=VK_SUCCESS)goto cleanup;}if(result){printf("PASS basic usability native: %d frames logical %dx%d drawable %dx%d validation=%d\n",frames,a->window.logical_width,a->window.logical_height,a->window.drawable_width,a->window.drawable_height,renderer.context.device->validation_enabled);running=0;}if(++stage>6000)goto cleanup;dirty=1;}
        if(workspace_smoke){if(stage==110)SDL_SetWindowSize(window,1100,760);if(stage==130)SDL_SetWindowSize(window,1440,900);if(!ps_workspace_smoke(a,stage,argv[2])){fprintf(stderr,"workspace smoke stage %d: %s\n",stage,a->workbench->notice);goto cleanup;}if(stage==10||stage==18||stage==64||stage==80||stage==115){char capture[PS_PATH_BYTES];snprintf(capture,sizeof(capture),"%s.%d.bmp",argv[2],stage);if(access(capture,F_OK)==0||vk_renderer_request_capture(&renderer,capture)!=VK_SUCCESS)goto cleanup;}if(stage==190&&vk_renderer_request_capture(&renderer,argv[2])!=VK_SUCCESS)goto cleanup;if(stage++==196){if(access(argv[2],F_OK)!=0)goto cleanup;printf("PASS workspace native: %d frames logical %dx%d drawable %dx%d validation=%d\n",frames,a->window.logical_width,a->window.logical_height,a->window.drawable_width,a->window.drawable_height,renderer.context.device->validation_enabled);running=0;}dirty=1;}
        if(a->bead_mode&&ps_bead_pump(a->workbench,&a->bead_run,elapsed_us))dirty=1;
        if(bead_smoke){
            if(stage==1&&!rolling)click(a,0);
            if(rolling&&stage==2){click(a,2);if(a->workbench->session->clock.completed_steps!=1)goto cleanup;}
            if(rolling&&stage==3){char first[PS_PATH_BYTES];snprintf(first,sizeof(first),"%s.first.bmp",argv[2]);if(access(first,F_OK)==0||vk_renderer_request_capture(&renderer,first)!=VK_SUCCESS)goto cleanup;}
            if(stage==5){click(a,1);if(a->bead_run.active||a->workbench->session->clock.running)goto cleanup;click(a,2);}
            if(stage==6)click(a,0);
            if(stage==3&&bounce){click(a,8);if(a->bead_run.scenario!=2||a->bead_run.active||a->workbench->session->clock.completed_steps)goto cleanup;click(a,8);click(a,8);if(a->bead_run.scenario!=1||a->viewer.selected!=1)goto cleanup;click(a,0);}
            const PsParticle *observed=ps_particle_find(&a->workbench->session->clock.particles,1);
            if(!bead_capture&&((bounce&&observed&&observed->v[2]>0)||(!bounce&&!rolling&&stage==10)||(rolling&&stage==1))){if(vk_renderer_request_capture(&renderer,argv[2])!=VK_SUCCESS)goto cleanup;bead_capture=1;}
            if(bounce&&bead_capture&&stage==80)click(a,9);
            if(a->workbench->session->clock.completed_steps==2000){
                if(!bead_finish){char final[PS_PATH_BYTES];snprintf(final,sizeof(final),"%s.final.bmp",argv[2]);if(access(final,F_OK)==0||vk_renderer_request_capture(&renderer,final)!=VK_SUCCESS)goto cleanup;}
                else if(bead_finish==3){click(a,6);char detail[PS_PATH_BYTES];snprintf(detail,sizeof(detail),"%s.details.bmp",argv[2]);if(access(detail,F_OK)==0||vk_renderer_request_capture(&renderer,detail)!=VK_SUCCESS)goto cleanup;}
                else if(bead_finish==6){printf("PASS bead native: %d frames; logical %dx%d drawable %dx%d; 2000 ticks; validation=%d\n",frames,a->window.logical_width,a->window.logical_height,a->window.drawable_width,a->window.drawable_height,renderer.context.device->validation_enabled);running=0;}
                bead_finish++;
            }
            if(++stage>2000)goto cleanup;dirty=1;
        }
        uint32_t changes=0;if(kit_ui_window_refresh_sdl(&a->window,window,&changes).code!=CORE_OK)goto cleanup;
        if(changes){SDL_Event cancel={0};cancel.type=SDL_WINDOWEVENT;cancel.window.event=SDL_WINDOWEVENT_SIZE_CHANGED;ps_attachment_event(a,&cancel);dirty=1;
            if(a->window.presentable&&(changes&(KIT_UI_WINDOW_GEOMETRY|KIT_UI_WINDOW_MODE|KIT_UI_WINDOW_VISIBILITY))){
                if(vk_renderer_recreate_swapchain(&renderer,window)!=VK_SUCCESS)goto cleanup;
                if(!ps_attachment_layout(a,a->window.logical_width,a->window.logical_height))goto cleanup;
            }
        }
        if(a->window.presentable&&(dirty||smoke||interactive_smoke||contact_smoke||p5d||p6d||p7d||qualification)){
            vk_renderer_set_logical_size(&renderer,(float)a->width,(float)a->height);
            Uint64 frame_start=SDL_GetPerformanceCounter();
            KitRenderCommandBuffer buffer={commands,PS_UI_COMMANDS,0};
            if(!ps_attachment_render(a,&render,&buffer)){
                if(++recoveries>3||vk_renderer_recreate_swapchain(&renderer,window)!=VK_SUCCESS){fprintf(stderr,"shared frame failed\n");goto cleanup;}
            }else{frames++;dirty=0;if(argc==1&&frames==1){puts("PROFILE normal_first_frame=1");fflush(stdout);}}
            double frame_ms=1000.0*(double)(SDL_GetPerformanceCounter()-frame_start)/(double)SDL_GetPerformanceFrequency();if(frame_ms>max_frame_ms)max_frame_ms=frame_ms;
        }
        if((smoke||interactive_smoke||contact_smoke||p5d||p6d||p7d||qualification)&&++stage>=48){if(access(qualification?qualification_capture:(interactive_smoke||contact_smoke||p5d||p6d||p7d)?argv[2]:argv[5],F_OK)!=0||frames<10||!renderer.context.device->validation_enabled){fprintf(stderr,"capture/frame/validation proof missing\n");goto cleanup;}
            if(qualification&&a->workbench->session->clock.now.ticks!=qualification_ticks)goto cleanup;
            printf("METRIC maximum_frame_ms=%.3f qualification=%d\n",max_frame_ms,qualification);
            printf("PASS shared UI native lifecycle: %d frames; logical %dx%d drawable %dx%d; validation enabled; artifact/refusal/buttons/camera/resize/hide/minimize/fullscreen/capture\n",frames,a->window.logical_width,a->window.logical_height,a->window.drawable_width,a->window.drawable_height);running=0;
        }
        SDL_Delay((smoke||interactive_smoke||contact_smoke||p5d||p6d||p7d||qualification)?30:16);
    }
    exit_code=0;
cleanup:
    if(renderer_ready)vk_renderer_wait_idle(&renderer);
    if(render_ready)kit_render_context_shutdown(&render);
    if(renderer_ready)vk_renderer_shutdown(&renderer);
    if(window)SDL_DestroyWindow(window);
    SDL_StopTextInput();SDL_Quit();if(a){ps_recording_free(a->workspace.recording);if(a->workbench){ps_workbench_close(a->workbench);free(a->workbench);}ps_viewer_close(&a->viewer);}free(commands);free(a);return exit_code;
}
