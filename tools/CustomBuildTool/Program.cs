/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex
 *
 */

namespace CustomBuildTool
{
    /// <summary>
    /// Provides the entry point and core command-line processing logic for the custom build tool application.
    /// </summary>
    public static class Program
    {
        /// <summary>
        /// Initializes the build environment and command-line arguments.
        /// </summary>
        /// <param name="Args">An array of command-line arguments.</param>
        /// <returns>A task that represents the asynchronous operation. The task result contains the process exit code.</returns>
        public static async Task<int> Main(string[] Args)
        {
            if (!await Build.InitializeBuildEnvironment())
                return 1;

            return await Program.InitializeCommandLine(Args);
        }

        /// <summary>
        /// Initializes the command-line interface, configuring global options and subcommands.
        /// </summary>
        /// <remarks>Sets up global options such as verbose output and argument file support, registers
        /// all available subcommands, and defines the default handler for missing arguments.</remarks>
        /// <returns>A task that represents the asynchronous operation and contains the process exit code.</returns>
        private static Task<int> InitializeCommandLine(string[] Args)
        {
            var rootCommand = new RootCommand("CustomBuildTool for System Informer.");

            // Global Options
            var verboseOption = new Option<bool>("-verbose", ["--verbose"])
            {
                Description = "Enables verbose output.",
                Recursive = true
            };
            rootCommand.Add(verboseOption);

            var analyzeOption = new Option<bool>("-analyze", ["--analyze"])
            {
                Description = "Enables MSVC code analysis (/analyze) with SARIF logs.",
                Recursive = true
            };
            rootCommand.Add(analyzeOption);

            var argsFileOption = new Option<string>("-argsfile")
            {
                Description = "Read arguments from a file instead of the command line.",
                Recursive = true
            };
            rootCommand.Add(argsFileOption);

            var nativeOption = new Option<bool>("-native", ["--native"])
            {
                Description = "Enables the best enhanced instruction set (/arch) supported by this machine.",
                Recursive = true
            };
            rootCommand.Add(nativeOption);

            // Subcommands
            rootCommand.Add(CreateWriteToolsIdCommand());
            rootCommand.Add(CreateDriverVersionCommand());
            rootCommand.Add(CreateCleanupCommand());
            rootCommand.Add(CreateAzSignCommand());
            rootCommand.Add(CreateCleanSdkCommand());
            rootCommand.Add(CreateCheckMsvcCommand());
            rootCommand.Add(CreateInstallMsvcCommand());
            rootCommand.Add(CreateDynDataCommand());
            rootCommand.Add(CreateScriptsCommand());
            rootCommand.Add(CreateBuildDeltaCommand());
            rootCommand.Add(CreateBuildPatchCommand());
            rootCommand.Add(CreateRotateSetupCommand());
            rootCommand.Add(CreatePhAppPubGenCommand());
            rootCommand.Add(CreatePhntHeadersGenCommand());
            rootCommand.Add(CreateKphSignCommand());
            rootCommand.Add(CreateBuildCatalogCommand());
            rootCommand.Add(CreateDecryptCommand());
            rootCommand.Add(CreateEncryptCommand());
            rootCommand.Add(CreateReflowCommand());
            rootCommand.Add(CreateReflowValidCommand(verboseOption));
            rootCommand.Add(CreateReflowRevertCommand());
            rootCommand.Add(CreateVtScanCommand());
            rootCommand.Add(CreateDevEnvBuildCommand());
            rootCommand.Add(CreateBinCommand(verboseOption, analyzeOption, nativeOption));
            rootCommand.Add(CreatePipelineBuildCommand(verboseOption, analyzeOption));
            rootCommand.Add(CreatePipelinePackageCommand(verboseOption));
            rootCommand.Add(CreatePipelineDeployCommand(verboseOption));
            rootCommand.Add(CreateMsixBuildCommand(verboseOption));
            rootCommand.Add(CreateSdkCommand(verboseOption));
            rootCommand.Add(CreateDebugCommand(verboseOption, analyzeOption, nativeOption));
            rootCommand.Add(CreateReleaseCommand(verboseOption, analyzeOption, nativeOption));
            rootCommand.Add(CreateCMakeBuildCommand(verboseOption));
            rootCommand.Add(CreateCMakeBinCommand(verboseOption));
            rootCommand.Add(CreateCMakeReleaseCommand(verboseOption));
            rootCommand.Add(CreateCMakePipelineBuildCommand(verboseOption));
            rootCommand.Add(CreateCMakePipelinePackageCommand(verboseOption));
            rootCommand.Add(CreateCMakePipelineDeployCommand(verboseOption));
            rootCommand.Add(CreateCheckThirdPartyCommand());
            rootCommand.Add(CreatePortServicesCommand());
            rootCommand.Add(CreateUpdateCopyrightCommand());
            rootCommand.Add(BuildSbom.CreateSbomCommand());
            rootCommand.Add(BuildSbom.CreateGithubSubmitSbomCommand());
            rootCommand.Add(BuildSbom.CreateGithubCreateReleaseCommand());
            rootCommand.Add(BuildSbom.CreateGithubAttestSbomCommand());
            rootCommand.Add(BuildDriverSbom.CreateDriverSbomCommand());
            rootCommand.Add(BuildDriverSbom.CreateDriverSbomSignCommand());

            // Default handler when no command is provided
            rootCommand.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(verboseOption);
                Dictionary<string, string> ProgramArgsHelp = new(StringComparer.OrdinalIgnoreCase)
                {
                    { "-argsfile", "Read arguments from a file instead of the command line." },

                    { "-build-debug", "Builds the debug configuration." },
                    { "-build-release", "Builds the release configuration." },
                    { "-build-devenv", "Builds using devenv configuration." },
                    { "-build-msix", "Builds MSIX store package." },
                    { "-build-zip", "Builds the binary package." },
                    { "-build-delta", "Creates an MSDelta delta from the latest release setup to the build output setup." },
                    { "-build-patch", "Creates a PatchAPI patch from the latest release setup to the build output setup." },
                    { "-rotate-setup", "Rotates setup.zip bytes into setup.rag and generates setuprag.c." },

                    { "-check_msvc", "Check required build dependencies are installed." },
                    { "-check-thirdparty", "Checks thirdparty library versions against latest GitHub releases." },
                    { "-check-install", "Installs any missing build dependencies." },

                    { "-cleanup", "Cleans up the build environment." },
                    { "-cleansdk", "Cleans SDK build artifacts (internal)." },

                    { "-cmake-bin", "Builds the binary package using CMake (clang)." },
                    { "-cmake-pipeline-build", "Performs pipeline build operations using CMake (clang)." },
                    { "-cmake-pipeline-deploy", "Deploys pipeline artifacts using CMake (clang)." },
                    { "-cmake-pipeline-package", "Packages pipeline artifacts using CMake (clang)." },
                    { "-cmake-release", "Builds release configuration using CMake (clang)." },

                    { "-sign-az", "Creates signature files for build." },
                    { "-sign-kd", "Creates signature files for build." },

                    { "-decrypt", "Decrypts a file." },
                    { "-encrypt", "Encrypts a file." },

                    { "-sdk_headers_gen", "Generates public header files." },
                    { "-sdk_header_gen", "Generates single native header." },

                    { "-pipeline-build", "Performs pipeline build operations." },
                    { "-pipeline-deploy", "Deploys pipeline artifacts." },
                    { "-pipeline-package", "Packages pipeline artifacts." },

                    { "-analyze", "Enables MSVC code analysis (/analyze) with SARIF logs." },
                    { "-help", "Shows this help message." },
                    { "-verbose", "Enables verbose output." },

                    { "-dyndata", "Generates dynamic data." },
                    { "-scripts", "Generates the script files." },
                    { "-portsgen", "Generates the port-service table from the IANA registry." },
                    { "-reflowrevert", "Revert export header to previous state." },
                    { "-reflowvalid", "Validates the current export header." },
                    { "-reflow", "Generates export header definitions." },
                    { "-vtscan", "Uploads a file to VirusTotal for scanning." },
                    { "-update-copyright", "Updates per-author copyright years from git history." },
                    { "-write-tools-id", "Writes the tools id file (internal)." },
                    { "-driver-version", "Prints the version for the kernel driver (internal)." },
                    { "-sbom", "Generates SPDX and CycloneDX SBOM files." },
                    { "-github-submit-sbom", "Submits the SBOM dependency snapshot to GitHub." },
                    { "-github-create-release", "Creates or updates a GitHub release and uploads assets." },
                    { "-github-attest-sbom", "Attests a release binary with an SPDX or CycloneDX SBOM." },
                    { "-sbom-driver", "Generates the WHCP SPDX 3.0 SBOM and VEX for the driver package." },
                };

                PrintErrorMessage("Missing required arguments. Use -h or --help for valid commands.");
                Console.WriteLine();
            });

            rootCommand.Add(new VersionOption());
            rootCommand.Add(new DiagramDirective());
            rootCommand.Add(new System.CommandLine.Completions.SuggestDirective());

            // Delegate file tokenization and read errors to System.CommandLine response files.
            var arguments = new List<string>(Args.Length);
            for (int index = 0; index < Args.Length; index++)
            {
                if (Args[index].Equals("-argsfile", StringComparison.Ordinal))
                {
                    if (++index == Args.Length || string.IsNullOrWhiteSpace(Args[index]))
                    {
                        PrintErrorMessage("-argsfile requires a file path.");
                        return Task.FromResult(1);
                    }

                    arguments.Add("@" + Args[index]);
                }
                else
                {
                    arguments.Add(Args[index]);
                }
            }

            return rootCommand.Parse(arguments.ToArray()).InvokeAsync(new InvocationConfiguration
            {
                EnableDefaultExceptionHandler = true,
                ProcessTerminationTimeout = TimeSpan.FromSeconds(2)
            });
        }

        /// <summary>
        /// Creates a command that writes the tool ID file.
        /// </summary>
        /// <returns>A command configured to execute the tool ID file writing operation.</returns>
        private static Command CreateWriteToolsIdCommand()
        {
            var cmd = new Command("-write-tools-id", "Writes the tools id file (internal).");
            cmd.SetAction(_ => BuildToolsId.WriteToolsId());
            return cmd;
        }

        /// <summary>
        /// Creates a command that prints the version for the kernel driver.
        /// </summary>
        /// <returns>A command configured to print the kernel driver version.</returns>
        private static Command CreateDriverVersionCommand()
        {
            var cmd = new Command("-driver-version", "Prints the version for the kernel driver (internal).");
            cmd.SetAction(_ => Console.WriteLine($"{Build.BuildVersionMajor}.{Build.BuildVersionMinor}.{Build.BuildVersionBuild()}.{Build.BuildVersionRevision()}"));
            return cmd;
        }

        /// <summary>
        /// Creates a command that cleans the build environment and displays build statistics.
        /// </summary>
        /// <returns>A command configured to perform cleanup operations and show build statistics.</returns>
        private static Command CreateCleanupCommand()
        {
            var cmd = new Command("-cleanup", "Cleans up the build environment.");
            cmd.SetAction(_ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                Build.CleanupBuildEnvironment();
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that generates signature files for a specified build path.
        /// </summary>
        /// <returns>A Command object configured to sign files using Azure.</returns>
        private static Command CreateAzSignCommand()
        {
            var cmd = new Command("-azsign", "Creates signature files for build.");
            var pathArg = new Argument<string>("path")
            {
                Description = "Path to sign"
            };
            cmd.Add(pathArg);
            cmd.SetAction(ParseResult =>
            {
                try
                {
                    string path = ParseResult.GetValue(pathArg);
                    BuildToolsId.CheckForOutOfDateTools();
                    if (!BuildAzure.SignFiles(path)) Environment.Exit(1);
                    return Task.CompletedTask;
                }
                catch (Exception exception)
                {
                    return Task.FromException(exception);
                }
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that cleans SDK build artifacts for all supported architectures.
        /// </summary>
        /// <returns>A command configured to clean SDK build artifacts.</returns>
        private static Command CreateCleanSdkCommand()
        {
            var cmd = new Command("-cleansdk", "Cleans SDK build artifacts (internal).");
            cmd.SetAction(_ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Build32bit | BuildFlags.Build64bit | BuildFlags.BuildArm64bit | BuildFlags.BuildVerbose | BuildFlags.BuildApi;
                if (!Build.BuildSolutionParallel("SystemInformer.sln", flags)) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that verifies the required MSVC build dependencies are installed.
        /// </summary>
        /// <returns>A command configured to check for MSVC build dependencies and display build statistics.</returns>
        private static Command CreateCheckMsvcCommand()
        {
            var cmd = new Command("-check_msvc", "Check required build dependencies are installed.");
            cmd.SetAction(_ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                if (!BuildVisualStudio.CheckBuildDependencies()) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that installs any missing MSVC build dependencies.
        /// </summary>
        /// <returns>A command configured to handle the installation of missing MSVC build dependencies.</returns>
        private static Command CreateInstallMsvcCommand()
        {
            var cmd = new Command("-install_msvc", "Installs any missing build dependencies.");
            cmd.SetAction(async _ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                if (!await BuildVisualStudio.InstallBuildDependencies()) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that processes dynamic data using a specified argument.
        /// </summary>
        /// <returns>A command configured to handle dynamic data operations.</returns>
        private static Command CreateDynDataCommand()
        {
            var cmd = new Command("-dyndata", "Builds dynamic data.");
            var arg = new Argument<string>("arg")
            {
                Description = "Dynamic data argument (optional)",
                DefaultValueFactory = _ => string.Empty
            };
            var platform = new Argument<string>("platform")
            {
                Description = "Platform of the output directory: x64, ARM64 or Win32 (with an output directory)",
                DefaultValueFactory = _ => string.Empty
            };
            cmd.Add(arg);
            cmd.Add(platform);
            cmd.SetAction(ParseResult =>
            {
                string a = ParseResult.GetValue(arg);
                string p = ParseResult.GetValue(platform);
                BuildToolsId.CheckForOutOfDateTools();

                if (!Build.BuildDynamicData(a, p))
                    Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that writes the script files of the script manifest to an output directory.
        /// </summary>
        /// <returns>A command that generates the script files.</returns>
        private static Command CreateScriptsCommand()
        {
            var cmd = new Command("-scripts", "Generates the script files.");
            var arg = new Argument<string>("outdir")
            {
                Description = "Output directory"
            };
            var platform = new Argument<string>("platform")
            {
                Description = "Platform of the output directory: x64, ARM64 or Win32"
            };
            cmd.Add(arg);
            cmd.Add(platform);
            cmd.SetAction(ParseResult =>
            {
                string a = ParseResult.GetValue(arg);
                string p = ParseResult.GetValue(platform);
                BuildToolsId.CheckForOutOfDateTools();

                if (!Build.BuildScripts(a, p))
                    Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that rotates setup.zip into setup.rag and generates setuprag.c.
        /// </summary>
        /// <returns>A command configured to rotate the setup package.</returns>
        private static Command CreateRotateSetupCommand()
        {
            var cmd = new Command("-rotate-setup", "Rotates setup.zip bytes into setup.rag and generates setuprag.c.");
            cmd.SetAction(_ =>
            {
                try
                {
                    var rotation = BuildRotate.RotateSetupFile("setup.zip", "setup.rag");
                    BuildRotate.GenerateRotationSource("setuprag.c", rotation.Count, rotation.Left);
                    Program.PrintColorMessage($"Created setup.rag and setuprag.c (rotate {(rotation.Left ? "left" : "right")} {rotation.Count} bits).", ConsoleColor.Green);
                }
                catch (Exception exception)
                {
                    Program.PrintErrorMessage(exception);
                    Environment.Exit(1);
                }
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that downloads the latest setup and creates an MSDelta delta to the build output setup.
        /// </summary>
        /// <returns>A command configured to create and verify the setup delta.</returns>
        private static Command CreateBuildDeltaCommand()
        {
            var cmd = new Command("-build-delta", "Creates an MSDelta delta from the latest release setup to the build output setup.");
            cmd.Aliases.Add("-delta-build");
            var channelOpt = new Option<string>("-channel")
            {
                Description = "Build channel (release or canary)",
                DefaultValueFactory = _ => "release"
            };
            channelOpt.AcceptOnlyFromAmong("release", "canary");
            cmd.Add(channelOpt);
            cmd.SetAction(async ParseResult =>
            {
                string channel = ParseResult.GetValue(channelOpt);
                BuildToolsId.CheckForOutOfDateTools();

                if (!await BuildDelta.CreateDelta(channel))
                    Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that downloads the latest setup and creates a PatchAPI patch to the build output setup.
        /// </summary>
        /// <returns>A command configured to create and verify the setup patch.</returns>
        private static Command CreateBuildPatchCommand()
        {
            var cmd = new Command("-build-patch", "Creates a PatchAPI patch from the latest release setup to the build output setup.");
            cmd.Aliases.Add("-patch-build");
            var channelOpt = new Option<string>("-channel")
            {
                Description = "Build channel (release or canary)",
                DefaultValueFactory = _ => "release"
            };
            channelOpt.AcceptOnlyFromAmong("release", "canary");
            cmd.Add(channelOpt);
            cmd.SetAction(async ParseResult =>
            {
                string channel = ParseResult.GetValue(channelOpt);
                BuildToolsId.CheckForOutOfDateTools();

                //if (!await BuildDelta.CreatePatch(channel))
                    Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that regenerates the NetworkTools port-service table from the IANA registry.
        /// </summary>
        /// <returns>A command configured to generate the port-service table.</returns>
        private static Command CreatePortServicesCommand()
        {
            var cmd = new Command("-portsgen", "Generates the NetworkTools port-service table from the IANA registry.");
            cmd.SetAction(_ =>
            {
                if (!BuildPortServices.GeneratePortServices())
                    Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that updates per-author copyright years from git history.
        /// </summary>
        /// <returns>A command configured to update copyright years.</returns>
        private static Command CreateUpdateCopyrightCommand()
        {
            var cmd = new Command("-update-copyright", "Updates per-author copyright years from git history.");
            var arg = new Argument<string>("path")
            {
                Description = "File or directory to process (optional, defaults to repo root)",
                DefaultValueFactory = _ => string.Empty
            };
            cmd.Add(arg);
            cmd.SetAction(ParseResult =>
            {
                string p = ParseResult.GetValue(arg);
                if (!BuildCopyright.UpdateCopyrightYears(p))
                    Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that generates public header files.
        /// </summary>
        /// <returns>A Command object configured to generate public header files.</returns>
        private static Command CreatePhAppPubGenCommand()
        {
            var cmd = new Command("-phapppub_gen", "Generates public header files.");
            cmd.Aliases.Add("-sdk_headers_gen");
            cmd.SetAction(_ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                if (!Build.BuildPublicHeaderFiles()) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that generates a single native header file.
        /// </summary>
        /// <returns>A configured command for generating a single native header.</returns>
        private static Command CreatePhntHeadersGenCommand()
        {
            var cmd = new Command("-phnt_headers_gen", "Builds single native header.");
            cmd.Aliases.Add("-sdk_header_gen");
            cmd.SetAction(_ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                if (!Build.BuildSingleNativeHeader()) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that generates signature files for the build process using a specified key name.
        /// </summary>
        /// <returns>A command configured to generate signature files with the provided key name.</returns>
        private static Command CreateKphSignCommand()
        {
            var cmd = new Command("-kphsign", "Creates signature files for build.");
            var arg = new Argument<string>("keyName")
            {
                Description = "Key name"
            };
            cmd.Add(arg);
            cmd.SetAction(ParseResult =>
            {
                string k = ParseResult.GetValue(arg);

                BuildToolsId.CheckForOutOfDateTools();

                if (!BuildVerify.CreateSigFile("kph", k, Build.BuildCanary))
                {
                    Environment.Exit(1);
                }
            });
            return cmd;
        }

        private static Command CreateBuildCatalogCommand()
        {
            var cmd = new Command("-build-cat", "Generates a SHA-256 catalog for binary package files.");
            var sourceArg = new Argument<string>("source") { Description = "Package source directory" };
            var outputArg = new Argument<string>("output") { Description = "Catalog file path" };
            cmd.Add(sourceArg);
            cmd.Add(outputArg);
            cmd.SetAction(ParseResult =>
            {
                try
                {
                    Zip.CreateBuildCatalog(
                        ParseResult.GetValue(sourceArg),
                        ParseResult.GetValue(outputArg));
                }
                catch (Exception exception)
                {
                    Program.PrintErrorMessage(exception);
                    Environment.Exit(1);
                }
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that decrypts a file using parameters specified in a configuration file.
        /// </summary>
        /// <returns>A command configured to perform file decryption.</returns>
        private static Command CreateDecryptCommand()
        {
            var cmd = new Command("-decrypt", "Decrypts a file.");
            var configOpt = new Option<string>("-config")
            {
                Description = "Config file"
            };
            cmd.Add(configOpt);
            cmd.SetAction(ParseResult =>
            {
                string config = ParseResult.GetValue(configOpt);
                BuildToolsId.CheckForOutOfDateTools();
                var vargs = Utils.ParseArgumentsFromFile(config);
                if (!BuildVerify.DecryptFile(vargs["-input"], vargs["-output"], vargs["-secret"], vargs["-salt"], vargs["-Iterations"]))
                    Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that encrypts a file using options specified in a configuration file.
        /// </summary>
        /// <returns>A command configured to perform file encryption.</returns>
        private static Command CreateEncryptCommand()
        {
            var cmd = new Command("-encrypt", "Encrypts a file.");
            var configOpt = new Option<string>("-config")
            {
                Description = "Config file"
            };
            cmd.Add(configOpt);
            cmd.SetAction(ParseResult =>
            {
                string config = ParseResult.GetValue(configOpt);
                BuildToolsId.CheckForOutOfDateTools();
                var vargs = Utils.ParseArgumentsFromFile(config);
                if (!BuildVerify.EncryptFile(vargs["-input"], vargs["-output"], vargs["-secret"], vargs["-salt"], vargs["-Iterations"]))
                    Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that exports the current export definitions.
        /// </summary>
        /// <returns>A Command object configured to perform the export operation.</returns>
        private static Command CreateReflowCommand()
        {
            var cmd = new Command("-reflow", "Exports the current export definitions.");
            cmd.SetAction(_ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                Build.ExportDefinitions(true);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that validates the current export definitions.
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <returns>A command configured to validate export definitions.</returns>
        private static Command CreateReflowValidCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-reflowvalid", "Validates the current export definitions.");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                Build.SetupBuildEnvironment(false);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);
                if (!Build.BuildValidateExportDefinitions(flags)) Environment.Exit(1);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that reverts export definitions to their previous state.
        /// </summary>
        /// <returns>A command configured to execute the revert operation.</returns>
        private static Command CreateReflowRevertCommand()
        {
            var cmd = new Command("-reflowrevert", "Revert export definitions to previous state.");
            cmd.SetAction(_ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                Build.ExportDefinitionsRevert();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that uploads a specified file to VirusTotal for scanning.
        /// </summary>
        /// <returns>A command configured to handle file uploads to VirusTotal.</returns>
        private static Command CreateVtScanCommand()
        {
            var cmd = new Command("-vtscan", "Uploads a file to VirusTotal for scanning.");
            var fileOpt = new Option<string>("-file")
            {
                Description = "File to scan"
            };
            cmd.Add(fileOpt);
            cmd.SetAction(async ParseResult =>
            {
                string file = ParseResult.GetValue(fileOpt);
                BuildToolsId.CheckForOutOfDateTools();
                await BuildVirusTotal.UploadScanFile(file);
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that executes the specified DevEnv build command.
        /// </summary>
        /// <returns>A Command object configured to run the DevEnv build process.</returns>
        private static Command CreateDevEnvBuildCommand()
        {
            var arg = new Argument<string>("command")
            {
                Description = "DevEnv command"
            };
            var cmd = new Command("-devenv-build", "Runs devenv build.");
            cmd.Aliases.Add("-build-devenv");
            cmd.SetAction(ParseResult =>
            {
                string c = ParseResult.GetValue(arg);
                BuildToolsId.CheckForOutOfDateTools();
                Build.SetupBuildEnvironment(true);
                Utils.ExecuteDevEnvCommand(c);
                Build.ShowBuildStats();
            });
            cmd.Add(arg);
            return cmd;
        }

        /// <summary>
        /// Creates a command that builds the binary package with optional verbose output.
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output during the build process.</param>
        /// <param name="AnalyzeOption">Specifies whether to enable code analysis during the build process.</param>
        /// <param name="NativeOption">Specifies whether to enable the best instruction set supported by this machine.</param>
        /// <returns>A Command object configured to build the binary package.</returns>
        private static Command CreateBinCommand(Option<bool> VerboseOption, Option<bool> AnalyzeOption, Option<bool> NativeOption)
        {
            var cmd = new Command("-bin", "Builds the binary package.");
            cmd.Aliases.Add("-build-zip");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                bool analyze = ParseResult.GetValue(AnalyzeOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None) | (analyze ? BuildFlags.BuildAnalyze : BuildFlags.None);
                if (ParseResult.GetValue(NativeOption)) Build.SetupNativeSimdExtensions();
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.BuildSolutionParallel("SystemInformer.sln", flags))
                    Environment.Exit(1);
                if (!Build.BuildSolutionParallel("plugins\\Plugins.sln", flags))
                    Environment.Exit(1);
                if (!Build.BuildCollectAnalyzeLogs(flags))
                    Environment.Exit(1);

                if (!Build.CopyTextFiles(true, flags))
                    Environment.Exit(1);
                if (!Build.BuildBinZip(flags))
                    Environment.Exit(1);
                if (!Build.CopyTextFiles(false, flags))
                    Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that executes pipeline build operations, including environment setup, solution builds, and
        /// post-build tasks.
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output during the build process.</param>
        /// <param name="AnalyzeOption">Specifies whether to enable code analysis during the build process.</param>
        /// <returns>A command configured to perform pipeline build operations.</returns>
        private static Command CreatePipelineBuildCommand(Option<bool> VerboseOption, Option<bool> AnalyzeOption)
        {
            var cmd = new Command("-pipeline-build", "Performs pipeline build operations.");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                bool analyze = ParseResult.GetValue(AnalyzeOption);
                BuildToolsId.CheckForOutOfDateTools();
                Win32.SetLowIntegrityForProcesses();

                BuildFlags flags = BuildFlags.Release | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None) | (analyze ? BuildFlags.BuildAnalyze : BuildFlags.None);

                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);
                Build.CopySourceLink(true);

                if (!Build.BuildSolutionParallel("SystemInformer.sln", flags))
                    Environment.Exit(1);
                if (!Build.BuildSolutionParallel("plugins\\Plugins.sln", flags))
                    Environment.Exit(1);

                Build.CopyWow64Files(flags);
                if (!Build.CopySettingsSchemaFile(flags)) Environment.Exit(1);
                if (!Build.BuildCollectAnalyzeLogs(flags)) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that packages pipeline artifacts with optional verbose output.
        /// </summary>
        /// <param name="VerboseOption">Enables verbose output during packaging when set to true.</param>
        /// <returns>A command configured to package pipeline artifacts.</returns>
        private static Command CreatePipelinePackageCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-pipeline-package", "Packages pipeline artifacts.");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildFlags flags = BuildFlags.Release | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                BuildToolsId.CheckForOutOfDateTools();
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.ResignFiles("bin")) Environment.Exit(1);
                if (!Build.CopyTextFiles(true, flags)) Environment.Exit(1);
                if (!Build.BuildBinZip(flags)) Environment.Exit(1);

                foreach (var (channel, _) in BuildConfig.Build_Channels)
                {
                    if (!Build.BuildSetupExe(channel, flags))
                        Environment.Exit(1);
                }

                if (!Build.CopyTextFiles(false, flags)) Environment.Exit(1);
                if (!Build.BuildPdbZip(false, flags)) Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that deploys pipeline artifacts with optional verbose output.
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose logging during deployment.</param>
        /// <returns>A command configured to deploy pipeline artifacts.</returns>
        private static Command CreatePipelineDeployCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-pipeline-deploy", "Deploys pipeline artifacts.");
            cmd.SetAction(async ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!await BuildDeploy.BuildUpdateServerConfig(flags))
                    Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that builds an MSIX store package with optional verbose output.
        /// </summary>
        /// <param name="VerboseOption">Indicates whether verbose output is enabled during the build process.</param>
        /// <returns>A command configured to execute the MSIX build process.</returns>
        private static Command CreateMsixBuildCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-msix-build", "Builds MSIX store package.");
            cmd.Aliases.Add("-build-msix");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | BuildFlags.BuildMsix | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);
                Build.CopySourceLink(true);

                if (!Build.BuildSolutionParallel("SystemInformer.sln", flags)) Environment.Exit(1);
                if (!Build.BuildSolutionParallel("plugins\\Plugins.sln", flags)) Environment.Exit(1);
                if (!Build.CopyWow64Files(flags)) Environment.Exit(1);
                if (!Build.CopyTextFiles(true, flags)) Environment.Exit(1);
                if (!Build.BuildStorePackage(flags)) Environment.Exit(1);
                if (!Build.CopyTextFiles(false, flags)) Environment.Exit(1);
                if (!Build.BuildPdbZip(true, flags)) Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command for building the SDK package with configurable build options.
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output during the build process.</param>
        /// <returns>A command configured to build the SDK package with the specified options.</returns>
        private static Command CreateSdkCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-sdk", "Builds the SDK package.");
            var cmakeOpt = new Option<bool>("-cmake") { Description = "Use CMake" };
            var debugOpt = new Option<bool>("-Debug", ["-debug"]) { Description = "Debug build" };
            var releaseOpt = new Option<bool>("-release", ["-Release"]) { Description = "Release build" };
            var win32Opt = new Option<bool>("-Win32", ["-win32", "-WIN32"]) { Description = "Win32" };
            var x64Opt = new Option<bool>("-x64", ["-X64"]) { Description = "x64" };
            var arm64Opt = new Option<bool>("-arm64", ["-Arm64", "-ARM64"]) { Description = "ARM64" };

            cmd.Add(cmakeOpt); cmd.Add(debugOpt); cmd.Add(releaseOpt);
            cmd.Add(win32Opt); cmd.Add(x64Opt); cmd.Add(arm64Opt);
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                bool cmake = ParseResult.GetValue(cmakeOpt);
                bool debug = ParseResult.GetValue(debugOpt);
                bool release = ParseResult.GetValue(releaseOpt);
                bool win32 = ParseResult.GetValue(win32Opt);
                bool x64 = ParseResult.GetValue(x64Opt);
                bool arm64 = ParseResult.GetValue(arm64Opt);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.None;
                Build.SetupBuildEnvironment(false);

                if (verbose) flags |= BuildFlags.BuildVerbose;
                if (cmake) flags |= BuildFlags.BuildCMake;

                if (debug)
                {
                    flags |= BuildFlags.BuildDebug;
                    if (win32) flags |= BuildFlags.Build32bit;
                    else if (x64) flags |= BuildFlags.Build64bit;
                    else if (arm64) flags |= BuildFlags.BuildArm64bit;
                    else Environment.Exit(1);
                }
                else if (release)
                {
                    flags |= BuildFlags.BuildRelease;
                    if (win32) flags |= BuildFlags.Build32bit;
                    else if (x64) flags |= BuildFlags.Build64bit;
                    else if (arm64) flags |= BuildFlags.BuildArm64bit;
                    else Environment.Exit(1);
                }
                else Environment.Exit(1);

                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.CopyResourceFiles(flags)) Environment.Exit(1);
                if (!Build.CopySettingsSchemaFile(flags)) Environment.Exit(1);
                if (!Build.BuildSdk(flags)) Environment.Exit(1);
                if (!Build.CopyKernelDriver(flags)) Environment.Exit(1);
                if (!Build.CopyWow64Files(flags)) Environment.Exit(1);

                if (verbose) Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that builds the debug configuration.
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <param name="AnalyzeOption">Specifies whether to enable code analysis during the build process.</param>
        /// <param name="NativeOption">Specifies whether to enable the best instruction set supported by this machine.</param>
        /// <returns>A command configured to build the debug configuration.</returns>
        private static Command CreateDebugCommand(Option<bool> VerboseOption, Option<bool> AnalyzeOption, Option<bool> NativeOption)
        {
            var cmd = new Command("-debug", "Builds the debug configuration.");
            cmd.Aliases.Add("-build-debug");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                bool analyze = ParseResult.GetValue(AnalyzeOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Debug | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None) | (analyze ? BuildFlags.BuildAnalyze : BuildFlags.None);
                if (ParseResult.GetValue(NativeOption)) Build.SetupNativeSimdExtensions();
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.BuildSolutionParallel("SystemInformer.sln", flags)) Environment.Exit(1);
                if (!Build.BuildSolutionParallel("plugins\\Plugins.sln", flags)) Environment.Exit(1);
                if (!Build.CopySettingsSchemaFile(flags)) Environment.Exit(1);
                if (!Build.BuildCollectAnalyzeLogs(flags)) Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that builds the release configuration.
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <param name="AnalyzeOption">Specifies whether to enable code analysis during the build process.</param>
        /// <param name="NativeOption">Specifies whether to enable the best instruction set supported by this machine.</param>
        /// <returns>A command configured to build the release configuration.</returns>
        private static Command CreateReleaseCommand(Option<bool> VerboseOption, Option<bool> AnalyzeOption, Option<bool> NativeOption)
        {
            var cmd = new Command("-release", "Builds the release configuration.");
            cmd.Aliases.Add("-build-release");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                bool analyze = ParseResult.GetValue(AnalyzeOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None) | (analyze ? BuildFlags.BuildAnalyze : BuildFlags.None);
                if (ParseResult.GetValue(NativeOption)) Build.SetupNativeSimdExtensions();
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.BuildSolutionParallel("SystemInformer.sln", flags)) Environment.Exit(1);
                if (!Build.BuildSolutionParallel("plugins\\Plugins.sln", flags)) Environment.Exit(1);
                if (!Build.BuildCollectAnalyzeLogs(flags)) Environment.Exit(1);
                if (!Build.CopyWow64Files(flags)) Environment.Exit(1);
                if (!Build.CopyTextFiles(true, flags)) Environment.Exit(1);
                if (!Build.BuildBinZip(flags)) Environment.Exit(1);

                foreach (var (channel, _) in BuildConfig.Build_Channels)
                {
                    if (!Build.BuildSetupExe(channel, flags)) Environment.Exit(1);
                }

                if (!Build.CopyTextFiles(false, flags)) Environment.Exit(1);
                if (!Build.BuildPdbZip(false, flags)) Environment.Exit(1);
                if (!Build.BuildChecksumsFile()) Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that builds the project using CMake.
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <returns>A command configured to perform a CMake build.</returns>
        private static Command CreateCMakeBuildCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-cmake-build", "Builds using CMake.");
            var genOpt = new Option<string>("-generator") { Description = "Generator" };
            var toolOpt = new Option<string>("-toolchain") { Description = "Toolchain" };
            var confOpt = new Option<string>("-config") { Description = "Config" };
            cmd.Add(genOpt); cmd.Add(toolOpt); cmd.Add(confOpt);

            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                string generatorArg = ParseResult.GetValue(genOpt);
                string toolchainArg = ParseResult.GetValue(toolOpt);
                string configArg = ParseResult.GetValue(confOpt);

                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags configuration;
                if (string.IsNullOrWhiteSpace(configArg) || configArg.Equals("Release", StringComparison.OrdinalIgnoreCase))
                    configuration = BuildFlags.Release;
                else if (configArg.Equals("Debug", StringComparison.OrdinalIgnoreCase))
                    configuration = BuildFlags.Debug;
                else
                {
                    Program.PrintErrorMessage($"Unsupported configuration: {configArg}. Expected Debug or Release.");
                    Environment.Exit(1);
                    return;
                }

                BuildFlags flags = configuration | BuildFlags.BuildCMake | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                var generator = Utils.GetGeneratorFromString(generatorArg);
                var toolchain = Utils.GetToolchainFromString(toolchainArg);

                if (!Build.BuildSolutionCMake("SystemInformer", generator, toolchain, flags))
                    Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that builds the binary package using CMake (clang).
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <returns>A command configured to build the binary package using CMake.</returns>
        private static Command CreateCMakeBinCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-cmake-bin", "Builds the binary package using CMake (clang).");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | BuildFlags.BuildCMake | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.BuildSolutionCMakeMatrix("SystemInformer", BuildGenerator.Ninja,
                    [BuildToolchain.ClangMsvcX86, BuildToolchain.ClangMsvcAmd64, BuildToolchain.ClangMsvcArm64], flags))
                    Environment.Exit(1);

                if (!Build.CopyTextFiles(true, flags)) Environment.Exit(1);
                if (!Build.BuildBinZip(flags)) Environment.Exit(1);
                if (!Build.CopyTextFiles(false, flags)) Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that builds the release configuration using CMake (clang).
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <returns>A command configured to perform a CMake release build.</returns>
        private static Command CreateCMakeReleaseCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-cmake-release", "Builds release configuration using CMake (clang).");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | BuildFlags.BuildCMake | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.BuildSolutionCMakeMatrix("SystemInformer", BuildGenerator.Ninja,
                    [BuildToolchain.ClangMsvcX86, BuildToolchain.ClangMsvcAmd64, BuildToolchain.ClangMsvcArm64], flags))
                    Environment.Exit(1);

                if (!Build.CopyWow64Files(flags)) Environment.Exit(1);
                if (!Build.CopyTextFiles(true, flags)) Environment.Exit(1);
                if (!Build.BuildBinZip(flags)) Environment.Exit(1);

                foreach (var (channel, _) in BuildConfig.Build_Channels)
                {
                    if (!Build.BuildSetupExe(channel, flags)) Environment.Exit(1);
                }

                if (!Build.CopyTextFiles(false, flags)) Environment.Exit(1);
                if (!Build.BuildPdbZip(false, flags)) Environment.Exit(1);
                if (!Build.BuildChecksumsFile()) Environment.Exit(1);

                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that performs pipeline build operations using CMake (clang).
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <returns>A command configured for CMake pipeline builds.</returns>
        private static Command CreateCMakePipelineBuildCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-cmake-pipeline-build", "Performs pipeline build operations using CMake (clang).");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildFlags flags = BuildFlags.Release | BuildFlags.BuildCMake | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);

                BuildToolsId.CheckForOutOfDateTools();

                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);
                Build.CopySourceLink(true);

                if (!Build.BuildSolutionCMakeMatrix("SystemInformer", BuildGenerator.Ninja,
                    [BuildToolchain.ClangMsvcX86, BuildToolchain.ClangMsvcAmd64, BuildToolchain.ClangMsvcArm64], flags))
                    Environment.Exit(1);

                Build.CopyWow64Files(flags);
                if (!Build.CopySettingsSchemaFile(flags)) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that packages pipeline artifacts using CMake (clang).
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <returns>A command configured for CMake pipeline packaging.</returns>
        private static Command CreateCMakePipelinePackageCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-cmake-pipeline-package", "Packages pipeline artifacts using CMake (clang).");
            cmd.SetAction(ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | BuildFlags.BuildCMake | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.ResignFiles("bin-cmake")) Environment.Exit(1);
                if (!Build.CopyTextFiles(true, flags)) Environment.Exit(1);
                if (!Build.BuildBinZip(flags)) Environment.Exit(1);

                foreach (var (channel, _) in BuildConfig.Build_Channels)
                {
                    if (!Build.BuildSetupExe(channel, flags)) Environment.Exit(1);
                }

                if (!Build.CopyTextFiles(false, flags)) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that deploys pipeline artifacts using CMake (clang).
        /// </summary>
        /// <param name="VerboseOption">Specifies whether to enable verbose output.</param>
        /// <returns>A command configured for CMake pipeline deployment.</returns>
        private static Command CreateCMakePipelineDeployCommand(Option<bool> VerboseOption)
        {
            var cmd = new Command("-cmake-pipeline-deploy", "Deploys pipeline artifacts using CMake (clang).");
            cmd.SetAction(async ParseResult =>
            {
                bool verbose = ParseResult.GetValue(VerboseOption);
                BuildToolsId.CheckForOutOfDateTools();
                BuildFlags flags = BuildFlags.Release | BuildFlags.BuildCMake | (verbose ? BuildFlags.BuildVerbose : BuildFlags.None);
                Build.SetupBuildEnvironment(true);
                if (!Build.TryNormalizeBuildFlags(ref flags, true)) Environment.Exit(1);

                if (!Build.BuildPdbZip(false, flags)) Environment.Exit(1);
                if (!await BuildDeploy.BuildUpdateServerConfig(flags)) Environment.Exit(1);
                Build.ShowBuildStats();
            });
            return cmd;
        }

        /// <summary>
        /// Creates a command that checks thirdparty library versions against their latest GitHub releases.
        /// </summary>
        /// <returns>A command configured to check thirdparty library versions.</returns>
        private static Command CreateCheckThirdPartyCommand()
        {
            var cmd = new Command("-check-thirdparty", "Checks thirdparty library versions against latest GitHub releases.");
            cmd.SetAction(async _ =>
            {
                BuildToolsId.CheckForOutOfDateTools();
                await BuildThirdParty.CheckThirdPartyVersions();
                Build.ShowBuildStats();
            });
            return cmd;
        }

        // ==========================================
        // Console Helper Methods
        // ==========================================

        /// <summary>
        /// Prints a colorized message to the console.
        /// </summary>
        /// <param name="Message">The message to print.</param>
        /// <param name="Color">The console color to use.</param>
        /// <param name="Newline">Whether to append a newline.</param>
        /// <param name="Flags">Build flags for verbosity control.</param>
        public static void PrintColorMessage(string Message, ConsoleColor Color, bool Newline = true, BuildFlags Flags = BuildFlags.BuildVerbose)
        {
            if ((Flags & BuildFlags.BuildVerbose) == 0) return;

            if (Build.BuildIntegration)
            {
                var colorAnsi = ToAnsiCode(Color);
                if (Message.Contains('\n', StringComparison.OrdinalIgnoreCase))
                {
                    var text = new StringBuilder(Message.Length + 16);
                    int start = 0;
                    for (int i = 0; i < Message.Length; i++)
                    {
                        if (Message[i] == '\n')
                        {
                            text.Append(colorAnsi);
                            text.Append(Message, start, i - start + 1);
                            start = i + 1;
                        }
                    }
                    if (start < Message.Length) text.Append(colorAnsi).Append(Message, start, Message.Length - start);
                    text.Append("\e[0m");

                    if (Newline) Console.WriteLine(text.ToString());
                    else Console.Write(text.ToString());
                }
                else
                {
                    var colorReset = $"{colorAnsi}{Message}\e[0m";
                    if (Newline) Console.WriteLine(colorReset);
                    else Console.Write(colorReset);
                }
            }
            else
            {
                Console.ForegroundColor = Color;
                if (Newline) Console.WriteLine(Message);
                else Console.Write(Message);
                Console.ResetColor();
            }
        }

        /// <summary>
        /// Prints an error message using the MSBuild canonical error format
        /// ("origin : error CODE: message") so that MSBuild Exec tasks surface
        /// the message as a build error instead of a low-importance log message.
        /// </summary>
        /// <param name="Message">The error message to print.</param>
        /// <param name="Newline">Whether to append a newline.</param>
        /// <param name="Flags">Build flags for verbosity control.</param>
        public static void PrintErrorMessage(string Message, bool Newline = true, BuildFlags Flags = BuildFlags.BuildVerbose)
        {
            if ((Flags & BuildFlags.BuildVerbose) == 0) return;

            // MSBuild only parses the first line as the error, so multi-line messages
            // (e.g. captured tool output) use the first non-empty line as the summary
            // and the remaining lines are printed afterwards as plain log output.
            string summary = Message ?? string.Empty;
            string details = null;
            int newline = summary.IndexOfAny(['\r', '\n']);

            if (newline >= 0)
            {
                var lines = summary.Split(["\r\n", "\n", "\r"], StringSplitOptions.None);
                int first = Array.FindIndex(lines, line => !string.IsNullOrWhiteSpace(line));

                if (first >= 0)
                {
                    summary = lines[first].Trim();
                    details = string.Join(Environment.NewLine, lines, first + 1, lines.Length - first - 1).TrimEnd();
                }
                else
                {
                    summary = string.Empty;
                }

                if (string.IsNullOrEmpty(details))
                    details = null;
                else
                    Newline = true;
            }

            string text = $"CustomBuildTool : error CBT0001: {summary}";

            // MSBuild only matches the canonical format at the start of the line,
            // so avoid color escape sequences when the output is captured.
            if (Console.IsOutputRedirected)
            {
                if (Newline) Console.WriteLine(text);
                else Console.Write(text);
            }
            else
            {
                PrintColorMessage(text, ConsoleColor.Red, Newline, Flags);
            }

            if (details != null)
                Console.WriteLine(details);
        }

        /// <summary>
        /// Prints an exception as a single MSBuild canonical error line (type, message and
        /// innermost cause), followed by the full exception details as plain log output.
        /// </summary>
        /// <param name="Exception">The exception to print.</param>
        /// <param name="Context">Optional context shown in parentheses before the message.</param>
        /// <param name="Flags">Build flags for verbosity control.</param>
        public static void PrintErrorMessage(Exception Exception, string Context = null, BuildFlags Flags = BuildFlags.BuildVerbose)
        {
            if ((Flags & BuildFlags.BuildVerbose) == 0) return;

            var baseException = Exception.GetBaseException();
            var text = new StringBuilder();

            if (!string.IsNullOrEmpty(Context))
                text.Append('(').Append(Context).Append(") ");

            text.Append(Exception.GetType().Name).Append(": ").Append(Exception.Message);

            if (baseException != Exception)
                text.Append(" ---> ").Append(baseException.GetType().Name).Append(": ").Append(baseException.Message);

            // Only the first line of output is parsed as the error, so keep it on one line.
            text.Replace("\r\n", " ").Replace('\n', ' ').Replace('\r', ' ');

            PrintErrorMessage(text.ToString(), true, Flags);
            Console.WriteLine(Exception.ToString());
        }

        /// <summary>
        /// Converts a <see cref="ConsoleColor"/> to its ANSI escape sequence.
        /// </summary>
        /// <param name="Color">The console color.</param>
        /// <returns>The ANSI escape sequence string.</returns>
        public static string ToAnsiCode(ConsoleColor Color)
        {
            return Color switch
            {
                ConsoleColor.Black => "\e[30m",
                ConsoleColor.DarkBlue => "\e[34m",
                ConsoleColor.DarkGreen => "\e[32m",
                ConsoleColor.DarkCyan => "\e[36m",
                ConsoleColor.DarkRed => "\e[31m",
                ConsoleColor.DarkMagenta => "\e[35m",
                ConsoleColor.DarkYellow => "\e[33m",
                ConsoleColor.Gray => "\e[37m",
                ConsoleColor.DarkGray => "\e[90m",
                ConsoleColor.Blue => "\e[94m",
                ConsoleColor.Green => "\e[92m",
                ConsoleColor.Cyan => "\e[96m",
                ConsoleColor.Red => "\e[91m",
                ConsoleColor.Magenta => "\e[95m",
                ConsoleColor.Yellow => "\e[93m",
                ConsoleColor.White => "\e[97m",
                _ => "\e[0m"
            };
        }

        /// <summary>
        /// Creates a terminal hyperlink.
        /// </summary>
        /// <param name="Uri">The target URI.</param>
        /// <param name="Text">The display text.</param>
        /// <returns>A formatted string with the terminal escape sequence for a hyperlink.</returns>
        public static string CreateConsoleHyperlink(string Uri, string Text)
        {
            return $"\e]8;;{Uri}\e\\{Text}\e]8;;\e\\";
        }
    }
}
