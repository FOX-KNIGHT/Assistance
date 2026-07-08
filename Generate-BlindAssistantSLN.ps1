# Generate-BlindAssistantSLN.ps1
# Generates BlindAssistant.vcxproj and BlindAssistant.sln

$vcxprojContent = @"
<?xml version="1.0" encoding="utf-8"?>
<Project DefaultTargets="Build" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <ItemGroup Label="ProjectConfigurations">
    <ProjectConfiguration Include="Debug|x64">
      <Configuration>Debug</Configuration>
      <Platform>x64</Platform>
    </ProjectConfiguration>
    <ProjectConfiguration Include="Release|x64">
      <Configuration>Release</Configuration>
      <Platform>x64</Platform>
    </ProjectConfiguration>
  </ItemGroup>
  <PropertyGroup Label="Globals">
    <VCProjectVersion>17.0</VCProjectVersion>
    <ProjectGuid>{B11D4551-7A55-4C8D-9E11-A0A012345678}</ProjectGuid>
    <Keyword>Win32Proj</Keyword>
    <WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>
  </PropertyGroup>
  <Import Project="`$(VCTargetsPath)\Microsoft.Cpp.Default.props" />
  <PropertyGroup Condition="'`$(Configuration)|`$(Platform)'=='Debug|x64'" Label="Configuration">
    <ConfigurationType>Application</ConfigurationType>
    <UseDebugLibraries>true</UseDebugLibraries>
    <PlatformToolset>v143</PlatformToolset>
    <CharacterSet>Unicode</CharacterSet>
  </PropertyGroup>
  <PropertyGroup Condition="'`$(Configuration)|`$(Platform)'=='Release|x64'" Label="Configuration">
    <ConfigurationType>Application</ConfigurationType>
    <UseDebugLibraries>false</UseDebugLibraries>
    <PlatformToolset>v143</PlatformToolset>
    <CharacterSet>Unicode</CharacterSet>
  </PropertyGroup>
  <Import Project="`$(VCTargetsPath)\Microsoft.Cpp.props" />
  <ItemDefinitionGroup Condition="'`$(Configuration)|`$(Platform)'=='Debug|x64'">
    <ClCompile>
      <WarningLevel>Level3</WarningLevel>
      <SDLCheck>true</SDLCheck>
      <PreprocessorDefinitions>_DEBUG;_WINDOWS;%(PreprocessorDefinitions)</PreprocessorDefinitions>
      <ConformanceMode>true</ConformanceMode>
      <LanguageStandard>stdcpp17</LanguageStandard>
      <AdditionalIncludeDirectories>..\\opencv\\build\\include;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>
    </ClCompile>
    <Link>
      <SubSystem>Windows</SubSystem>
      <GenerateDebugInformation>true</GenerateDebugInformation>
      <AdditionalLibraryDirectories>..\\opencv\\build\\x64\\vc16\\lib;%(AdditionalLibraryDirectories)</AdditionalLibraryDirectories>
      <AdditionalDependencies>opencv_world4120d.lib;opencv_world4120.lib;gdiplus.lib;comctl32.lib;comdlg32.lib;sapi.lib;ole32.lib;%(AdditionalDependencies)</AdditionalDependencies>
    </Link>
  </ItemDefinitionGroup>
  <ItemDefinitionGroup Condition="'`$(Configuration)|`$(Platform)'=='Release|x64'">
    <ClCompile>
      <WarningLevel>Level3</WarningLevel>
      <Optimization>MaxSpeed</Optimization>
      <PreprocessorDefinitions>NDEBUG;_WINDOWS;%(PreprocessorDefinitions)</PreprocessorDefinitions>
      <ConformanceMode>true</ConformanceMode>
      <LanguageStandard>stdcpp17</LanguageStandard>
      <AdditionalIncludeDirectories>..\\opencv\\build\\include;%(AdditionalIncludeDirectories)</AdditionalIncludeDirectories>
    </ClCompile>
    <Link>
      <SubSystem>Windows</SubSystem>
      <EnableCOMDATFolding>true</EnableCOMDATFolding>
      <OptimizeReferences>true</OptimizeReferences>
      <AdditionalLibraryDirectories>..\\opencv\\build\\x64\\vc16\\lib;%(AdditionalLibraryDirectories)</AdditionalLibraryDirectories>
      <AdditionalDependencies>opencv_world4120.lib;gdiplus.lib;comctl32.lib;comdlg32.lib;sapi.lib;ole32.lib;%(AdditionalDependencies)</AdditionalDependencies>
    </Link>
  </ItemDefinitionGroup>
  <ItemGroup>
    <ClInclude Include="VoiceGuidance.h" />
    <ClInclude Include="KinematicsEngine.h" />
    <ClInclude Include="KalmanTracker.h" />
    <ClInclude Include="OccupancyGrid.h" />
    <ClInclude Include="HybridVisionEngine.h" />
    <ClInclude Include="VerifyPipeline.h" />
  </ItemGroup>
  <ItemGroup>
    <ClCompile Include="VoiceGuidance.cpp" />
    <ClCompile Include="KinematicsEngine.cpp" />
    <ClCompile Include="KalmanTracker.cpp" />
    <ClCompile Include="OccupancyGrid.cpp" />
    <ClCompile Include="HybridVisionEngine.cpp" />
    <ClCompile Include="VerifyPipeline.cpp" />
    <ClCompile Include="BlindAssistant_VC.cpp" />
  </ItemGroup>
  <Import Project="`$(VCTargetsPath)\Microsoft.Cpp.targets" />
</Project>
"@

Set-Content -Path "BlindAssistant\BlindAssistant.vcxproj" -Value $vcxprojContent -Encoding UTF8

$slnContent = @"
Microsoft Visual Studio Solution File, Format Version 12.00
# Visual Studio Version 17
VisualStudioVersion = 17.10.34916.146
MinimumVisualStudioVersion = 10.0.40219.1
Project("{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}") = "BlindAssistant", "BlindAssistant\BlindAssistant.vcxproj", "{B11D4551-7A55-4C8D-9E11-A0A012345678}"
EndProject
Global
	GlobalSection(SolutionConfigurationPlatforms) = preSolution
		Debug|x64 = Debug|x64
		Release|x64 = Release|x64
	EndGlobalSection
	GlobalSection(ProjectConfigurationPlatforms) = postSolution
		{B11D4551-7A55-4C8D-9E11-A0A012345678}.Debug|x64.ActiveCfg = Debug|x64
		{B11D4551-7A55-4C8D-9E11-A0A012345678}.Debug|x64.Build.0 = Debug|x64
		{B11D4551-7A55-4C8D-9E11-A0A012345678}.Release|x64.ActiveCfg = Release|x64
		{B11D4551-7A55-4C8D-9E11-A0A012345678}.Release|x64.Build.0 = Release|x64
	EndGlobalSection
EndGlobal
"@

Set-Content -Path "BlindAssistant.sln" -Value $slnContent -Encoding UTF8
Write-Host "BlindAssistant.sln and BlindAssistant.vcxproj generated successfully!" -ForegroundColor Green
