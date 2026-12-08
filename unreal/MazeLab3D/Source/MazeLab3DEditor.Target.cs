using UnrealBuildTool;
public class MazeLab3DEditorTarget : TargetRules {
 public MazeLab3DEditorTarget(TargetInfo Target):base(Target) {
 Type=TargetType.Editor;DefaultBuildSettings=BuildSettingsVersion.V6;IncludeOrderVersion=EngineIncludeOrderVersion.Unreal5_7;ExtraModuleNames.Add("MazeLab3D");
 }
}
