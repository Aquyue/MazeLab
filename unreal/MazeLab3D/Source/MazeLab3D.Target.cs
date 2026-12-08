using UnrealBuildTool;
public class MazeLab3DTarget : TargetRules {
 public MazeLab3DTarget(TargetInfo Target):base(Target) {
 Type=TargetType.Game;DefaultBuildSettings=BuildSettingsVersion.V6;IncludeOrderVersion=EngineIncludeOrderVersion.Unreal5_7;ExtraModuleNames.Add("MazeLab3D");
 }
}
