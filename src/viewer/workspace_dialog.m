/* Native file selection is app policy; persistence remains create-only. */
#import <Cocoa/Cocoa.h>
#include <string.h>
int ps_workspace_dialog(char *path,unsigned capacity,int save,int recording){
 @autoreleasepool {
  NSSavePanel *panel=save?[NSSavePanel savePanel]:[NSOpenPanel openPanel];
  [panel setTitle:save?@"Save Particle Sim artifact":@"Open Particle Sim artifact"];
  [panel setAllowedFileTypes:recording?@[@"psr"]:@[@"psa",@"psr"]];
  if(save)[panel setNameFieldStringValue:recording?@"recording.psr":@"experiment.psa"];
  else {[(NSOpenPanel *)panel setCanChooseDirectories:NO];[(NSOpenPanel *)panel setAllowsMultipleSelection:NO];}
  if([panel runModal]!=NSModalResponseOK)return 0;
  const char *selected=[[[panel URL] path] fileSystemRepresentation];
  if(!selected||strlen(selected)>=capacity)return 0;
  memcpy(path,selected,strlen(selected)+1);return 1;
 }
}
