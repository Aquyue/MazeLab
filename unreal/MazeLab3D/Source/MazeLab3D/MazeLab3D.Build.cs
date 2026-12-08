using UnrealBuildTool;
using System.IO;
public class MazeLab3D : ModuleRules {
 public MazeLab3D(ReadOnlyTargetRules Target) : base(Target) {
  PCHUsage=PCHUsageMode.UseExplicitOrSharedPCHs;
  bEnableExceptions=true;
  bUseUnity=false;
  IWYUSupport=IWYUSupport.None;
  PublicDependencyModuleNames.AddRange(new string[]{"Core","CoreUObject","Engine","InputCore","UMG","Slate","SlateCore","Json","JsonUtilities","ImageWrapper","RenderCore","MeshDescription","StaticMeshDescription"});
  PublicIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory,"../../../../src")));
 }
}


