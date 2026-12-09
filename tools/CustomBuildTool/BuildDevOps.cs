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
    /// Provides methods for interacting with Azure DevOps build information using environment variables and HTTP requests.
    /// </summary>
    public static partial class BuildDevOps
    {
        [GeneratedRegex(@"https://download\.microsoft\.com/download/[^\']+\.json", RegexOptions.IgnoreCase)]
        private static partial Regex AzureServiceTagsRegex();

        /// <summary>
        /// Provides a shared HTTP client instance for communicating with DevOps services.
        /// </summary>
        /// <remarks>This static instance is intended for reuse across multiple requests to optimize
        /// connection management and resource usage. Avoid disposing of this client directly; dispose of it only when the
        /// application is shutting down.</remarks>
        private static readonly HttpClient DevOpsHttpClient;

        /// <summary>
        /// The build ID from the environment variable <c>BUILD_BUILDID</c>.
        /// </summary>
        private static readonly string BaseBuild;

        /// <summary>
        /// The system access token from the environment variable <c>SYSTEM_ACCESSTOKEN</c>.
        /// </summary>
        private static readonly string BaseToken;

        /// <summary>
        /// The team project name from the environment variable <c>SYSTEM_TEAMPROJECT</c>.
        /// </summary>
        private static readonly string BaseName;

        /// <summary>
        /// The collection URI from the environment variable <c>SYSTEM_COLLECTIONURI</c>.
        /// </summary>
        private static readonly string BaseUrl;

        /// <summary>
        /// Initializes static members of the <see cref="BuildDevOps"/> class by reading required environment variables.
        /// </summary>
        static BuildDevOps()
        {
            DevOpsHttpClient = BuildHttpClient.CreateHttpClient();
            BaseBuild = Win32.GetEnvironmentVariable("BUILD_BUILDID");
            BaseToken = Win32.GetEnvironmentVariable("SYSTEM_ACCESSTOKEN");
            BaseName = Win32.GetEnvironmentVariable("SYSTEM_TEAMPROJECT");
            BaseUrl = Win32.GetEnvironmentVariable("SYSTEM_COLLECTIONURI");
        }

        /// <summary>
        /// Queries the Azure DevOps build API for the current build's queue time.
        /// </summary>
        /// <returns>
        /// A tuple containing a boolean indicating success or failure, and the <see cref="DateTime"/> representing the queue time of the build, or <see cref="DateTime.MinValue"/> if an error occurs.
        /// </returns>
        public static async Task<(bool Success, DateTime QueueTime)> BuildQueryQueueTime()
        {
            DateTime queueTime;
            if (string.IsNullOrWhiteSpace(BaseBuild) ||
                string.IsNullOrWhiteSpace(BaseToken) ||
                string.IsNullOrWhiteSpace(BaseName) ||
                string.IsNullOrWhiteSpace(BaseUrl))
            {
                queueTime = DateTime.UtcNow.Subtract(TimeSpan.FromMilliseconds(Environment.TickCount64));

                Console.WriteLine($"Build StartTime: {VT.YELLOW}{queueTime}{VT.RESET} (TickCount)");
                Console.WriteLine($"Build Elapsed: {VT.YELLOW}{(DateTimeOffset.UtcNow - queueTime)}{VT.RESET} (TickCount)");
                return (true, queueTime);
            }

            try
            {
                using HttpRequestMessage requestMessage = new HttpRequestMessage(HttpMethod.Get, $"{BaseUrl}/{BaseName}/_apis/build/builds/{BaseBuild}?api-version=7.1");
                requestMessage.Headers.Authorization = new AuthenticationHeaderValue("Bearer", BaseToken);
                requestMessage.Headers.Accept.Add(new MediaTypeWithQualityHeaderValue("application/json"));

                var content = await BuildHttpClient.SendMessage(DevOpsHttpClient, requestMessage, BuildInfoResponseContext.Default.BuildInfo);
                if (content == null)
                {
                    Program.PrintErrorMessage("Failed to deserialize the response.");
                    ArgumentNullException.ThrowIfNull((BuildInfo)null);
                }

                var offset = new DateTimeOffset(DateTime.SpecifyKind(content.QueueTime, DateTimeKind.Utc));

                Console.WriteLine($"Build QueueTime: {VT.GREEN}{content.QueueTime}{VT.RESET}");
                Console.WriteLine($"Build StartTime: {VT.GREEN}{content.StartTime}{VT.RESET}");
                Console.WriteLine($"Build Elapsed: {VT.GREEN}{(DateTimeOffset.UtcNow - offset)}{VT.RESET}");

                queueTime = offset.DateTime;
                return (true, queueTime);
            }
            catch (Exception ex)
            {
                Program.PrintErrorMessage(ex, "TickCount");
                queueTime = DateTime.UtcNow.Subtract(TimeSpan.FromMilliseconds(Environment.TickCount64));
                return (false, queueTime);
            }
        }

        /// <summary>
        /// Requests an OIDC token for the running pipeline from Azure DevOps.
        /// </summary>
        /// <returns>The token, or null if the pipeline variables are missing or the request fails.</returns>
        public static async Task<string> GetPipelineOidcToken()
        {
            string projectId = Win32.GetEnvironmentVariable("SYSTEM_TEAMPROJECTID");
            string planId = Win32.GetEnvironmentVariable("SYSTEM_PLANID");
            string jobId = Win32.GetEnvironmentVariable("SYSTEM_JOBID");

            if (string.IsNullOrWhiteSpace(BaseToken) ||
                string.IsNullOrWhiteSpace(BaseUrl) ||
                string.IsNullOrWhiteSpace(projectId) ||
                string.IsNullOrWhiteSpace(planId) ||
                string.IsNullOrWhiteSpace(jobId))
            {
                Program.PrintColorMessage("[DevOps-OidcToken] missing SYSTEM_ACCESSTOKEN, SYSTEM_COLLECTIONURI, SYSTEM_TEAMPROJECTID, SYSTEM_PLANID or SYSTEM_JOBID.", ConsoleColor.Red);
                return null;
            }

            string requestUrl = $"{BaseUrl.TrimEnd('/')}/{projectId}/_apis/distributedtask/hubs/build/plans/{planId}/jobs/{jobId}/oidctoken?api-version=7.2-preview.1";

            using HttpRequestMessage requestMessage = new HttpRequestMessage(HttpMethod.Post, requestUrl);
            requestMessage.Headers.Authorization = new AuthenticationHeaderValue("Bearer", BaseToken);
            requestMessage.Headers.Accept.Add(new MediaTypeWithQualityHeaderValue("application/json"));
            requestMessage.Content = new StringContent("{}", Encoding.UTF8, "application/json");

            var response = await BuildHttpClient.SendMessage(DevOpsHttpClient, requestMessage, BuildInfoResponseContext.Default.OidcTokenResponse);

            if (string.IsNullOrWhiteSpace(response?.OidcToken))
            {
                Program.PrintColorMessage("[DevOps-OidcToken] no oidcToken in the response.", ConsoleColor.Red);
                return null;
            }

            return response.OidcToken;
        }

        /// <summary>
        /// Downloads the Azure service tags JSON and returns all address prefixes.
        /// </summary>
        /// <returns>A list of address prefixes from the weekly service tags JSON file, or <c>null</c> on error.</returns>
        public static async IAsyncEnumerable<string> DownloadAzureServiceTags([EnumeratorCancellation] CancellationToken CancellationToken = default)
        {
            const string downloadPageUrl = "https://www.microsoft.com/download/details.aspx?id=56519";

            using var requestMessage = new HttpRequestMessage(HttpMethod.Get, downloadPageUrl);
            requestMessage.Headers.Accept.Add(new MediaTypeWithQualityHeaderValue("text/html"));

            using var response = await BuildHttpClient.SendRequestMessage(DevOpsHttpClient, requestMessage, CancellationToken);
            if (response == null || !response.IsSuccessStatusCode)
            {
                Program.PrintColorMessage("[DownloadAzureServiceTags] download page failed", ConsoleColor.Red);
                yield break;
            }

            await using var pageStream = await response.Content.ReadAsStreamAsync(CancellationToken);
            using var pageReader = new StreamReader(pageStream);
            char[] pageBuffer = new char[8192];
            string window = string.Empty;
            string downloadUrl = null;
            int pageCount;
            while ((pageCount = await pageReader.ReadAsync(pageBuffer.AsMemory(), CancellationToken)) != 0)
            {
                window += new string(pageBuffer, 0, pageCount);
                var match = AzureServiceTagsRegex().Match(window);
                if (match.Success)
                {
                    downloadUrl = match.Value;
                    break;
                }
                if (window.Length > 16384)
                    window = window[^16384..];
            }
            if (string.IsNullOrWhiteSpace(downloadUrl))
            {
                Program.PrintColorMessage("[DownloadAzureServiceTags] download url not found", ConsoleColor.Red);
                yield break;
            }

            using var jsonRequest = new HttpRequestMessage(HttpMethod.Get, downloadUrl);
            jsonRequest.Headers.Accept.Add(new MediaTypeWithQualityHeaderValue("application/json"));

            using var jsonResponse = await BuildHttpClient.SendRequestMessage(DevOpsHttpClient, jsonRequest, CancellationToken);
            if (jsonResponse == null || !jsonResponse.IsSuccessStatusCode)
            {
                Program.PrintColorMessage("[DownloadAzureServiceTags] json download failed", ConsoleColor.Red);
                yield break;
            }

            await using var stream = await jsonResponse.Content.ReadAsStreamAsync(CancellationToken);
            var tags = await JsonSerializer.DeserializeAsync(stream, BuildInfoResponseContext.Default.AzureServiceTagsResponse, CancellationToken);
            if (tags?.Values == null)
            {
                Program.PrintColorMessage("[DownloadAzureServiceTags] invalid json", ConsoleColor.Red);
                yield break;
            }

            var results = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (var value in tags.Values)
            {
                if (value?.Properties?.AddressPrefixes == null)
                    continue;

                foreach (var prefix in value.Properties.AddressPrefixes)
                {
                    if (!string.IsNullOrWhiteSpace(prefix) && results.Add(prefix))
                    {
                        yield return prefix;
                    }
                }
            }
        }
    }

    /// <summary>
    /// Provides a context for source generation of JSON serialization for <see cref="BuildInfo"/>.
    /// </summary>
    [JsonSourceGenerationOptions(DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull, GenerationMode = JsonSourceGenerationMode.Default)]
    [JsonSerializable(typeof(BuildInfo))]
    [JsonSerializable(typeof(AzureServiceTagsResponse))]
    [JsonSerializable(typeof(OidcTokenResponse))]
    public partial class BuildInfoResponseContext : JsonSerializerContext;

    /// <summary>
    /// Represents the response from the Azure DevOps pipeline OIDC token API.
    /// </summary>
    public class OidcTokenResponse
    {
        [JsonPropertyName("oidcToken")]
        public string OidcToken { get; set; }
    }

    public class AzureServiceTagsResponse
    {
        [JsonPropertyName("values")]
        public List<AzureServiceTag> Values { get; set; }
    }

    public class AzureServiceTag
    {
        [JsonPropertyName("properties")]
        public AzureServiceTagProperties Properties { get; set; }
    }

    public class AzureServiceTagProperties
    {
        [JsonPropertyName("addressPrefixes")]
        public List<string> AddressPrefixes { get; set; }
    }

    /// <summary>
    /// Represents the response from the Azure DevOps build API.
    /// </summary>
    public class BuildInfo
    {
        /// <summary>
        /// Gets or sets the repository links.
        /// </summary>
        [JsonPropertyName("_links")]
        public RepoLinks Links { get; set; }

        /// <summary>
        /// Gets or sets the build ID.
        /// </summary>
        [JsonPropertyName("id")]
        public int Id { get; set; }

        /// <summary>
        /// Gets or sets the build number.
        /// </summary>
        [JsonPropertyName("buildNumber")]
        public string BuildNumber { get; set; }

        /// <summary>
        /// Gets or sets the build status.
        /// </summary>
        [JsonPropertyName("status")]
        public string Status { get; set; }

        /// <summary>
        /// Gets or sets the time the build was queued.
        /// </summary>
        [JsonPropertyName("queueTime")]
        public DateTime QueueTime { get; set; }

        /// <summary>
        /// Gets or sets the time the build started.
        /// </summary>
        [JsonPropertyName("startTime")]
        public DateTime StartTime { get; set; }

        /// <summary>
        /// Gets or sets the build URL.
        /// </summary>
        [JsonPropertyName("url")]
        public string Url { get; set; }

        /// <summary>
        /// Gets or sets the build definition.
        /// </summary>
        [JsonPropertyName("definition")]
        public Definition Definition { get; set; }

        /// <summary>
        /// Gets or sets the project information.
        /// </summary>
        [JsonPropertyName("project")]
        public Project Project { get; set; }

        /// <summary>
        /// Gets or sets the build URI.
        /// </summary>
        [JsonPropertyName("uri")]
        public string Uri { get; set; }

        /// <summary>
        /// Gets or sets the source branch.
        /// </summary>
        [JsonPropertyName("sourceBranch")]
        public string SourceBranch { get; set; }

        /// <summary>
        /// Gets or sets the source version.
        /// </summary>
        [JsonPropertyName("sourceVersion")]
        public string SourceVersion { get; set; }

        /// <summary>
        /// Gets or sets the build priority.
        /// </summary>
        [JsonPropertyName("priority")]
        public string Priority { get; set; }

        /// <summary>
        /// Gets or sets the reason for the build.
        /// </summary>
        [JsonPropertyName("reason")]
        public string Reason { get; set; }

        /// <summary>
        /// Gets or sets the identity of the user the build was requested for.
        /// </summary>
        [JsonPropertyName("requestedFor")]
        public Identity RequestedFor { get; set; }

        /// <summary>
        /// Gets or sets the identity of the user who requested the build.
        /// </summary>
        [JsonPropertyName("requestedBy")]
        public Identity RequestedBy { get; set; }

        /// <summary>
        /// Gets or sets the date the build was last changed.
        /// </summary>
        [JsonPropertyName("lastChangedDate")]
        public DateTime LastChangedDate { get; set; }

        /// <summary>
        /// Gets or sets the identity of the user who last changed the build.
        /// </summary>
        [JsonPropertyName("lastChangedBy")]
        public Identity LastChangedBy { get; set; }

        /// <summary>
        /// Gets or sets the build parameters.
        /// </summary>
        [JsonPropertyName("parameters")]
        public string Parameters { get; set; }

        /// <summary>
        /// Gets or sets the build logs.
        /// </summary>
        [JsonPropertyName("logs")]
        public Logs Logs { get; set; }

        /// <summary>
        /// Gets or sets the repository information.
        /// </summary>
        [JsonPropertyName("repository")]
        public Repository Repository { get; set; }

        /// <summary>
        /// Gets or sets a value indicating whether the build is retained by a release.
        /// </summary>
        [JsonPropertyName("retainedByRelease")]
        public bool RetainedByRelease { get; set; }

        /// <summary>
        /// Gets or sets a value indicating whether the commit message is appended to the run name.
        /// </summary>
        [JsonPropertyName("appendCommitMessageToRunName")]
        public bool AppendCommitMessageToRunName { get; set; }

        // [JsonPropertyName("orchestrationPlan")]
        // public OrchestrationPlan OrchestrationPlan { get; set; }

        // [JsonPropertyName("plans")]
        // public List<Plan> Plans { get; set; }
    }

    /// <summary>
    /// Represents repository-related links in the build information.
    /// </summary>
    public class RepoLinks
    {
        /// <summary>
        /// Gets or sets the self-link.
        /// </summary>
        [JsonPropertyName("self")]
        public Link Self { get; set; }

        /// <summary>
        /// Gets or sets the web link.
        /// </summary>
        [JsonPropertyName("web")]
        public Link Web { get; set; }

        /// <summary>
        /// Gets or sets the source version display URI link.
        /// </summary>
        [JsonPropertyName("sourceVersionDisplayUri")]
        public Link SourceVersionDisplayUri { get; set; }

        /// <summary>
        /// Gets or sets the timeline link.
        /// </summary>
        [JsonPropertyName("timeline")]
        public Link Timeline { get; set; }

        /// <summary>
        /// Gets or sets the badge link.
        /// </summary>
        [JsonPropertyName("badge")]
        public Link Badge { get; set; }
    }

    /// <summary>
    /// Represents a hyperlink in the build information.
    /// </summary>
    public class Link
    {
        /// <summary>
        /// Gets or sets the hyperlink reference.
        /// </summary>
        [JsonPropertyName("href")]
        public string Href { get; set; }
    }

    /// <summary>
    /// Represents the build definition details.
    /// </summary>
    public class Definition
    {
        /// <summary>
        /// Gets or sets the definition ID.
        /// </summary>
        [JsonPropertyName("id")]
        public int Id { get; set; }

        /// <summary>
        /// Gets or sets the definition name.
        /// </summary>
        [JsonPropertyName("name")]
        public string Name { get; set; }

        /// <summary>
        /// Gets or sets the definition URL.
        /// </summary>
        [JsonPropertyName("url")]
        public string Url { get; set; }

        /// <summary>
        /// Gets or sets the definition URI.
        /// </summary>
        [JsonPropertyName("uri")]
        public string Uri { get; set; }

        /// <summary>
        /// Gets or sets the definition path.
        /// </summary>
        [JsonPropertyName("path")]
        public string Path { get; set; }

        /// <summary>
        /// Gets or sets the definition type.
        /// </summary>
        [JsonPropertyName("type")]
        public string Type { get; set; }

        /// <summary>
        /// Gets or sets the queue status.
        /// </summary>
        [JsonPropertyName("queueStatus")]
        public string QueueStatus { get; set; }

        /// <summary>
        /// Gets or sets the revision number.
        /// </summary>
        [JsonPropertyName("revision")]
        public int Revision { get; set; }

        /// <summary>
        /// Gets or sets the project associated with the definition.
        /// </summary>
        [JsonPropertyName("project")]
        public Project Project { get; set; }

        /// <inheritdoc/>
        public override string ToString()
        {
            return $"{this.Id} - {this.Name}";
        }
    }

    /// <summary>
    /// Represents a project in Azure DevOps.
    /// </summary>
    public class Project
    {
        /// <summary>
        /// Gets or sets the project ID.
        /// </summary>
        [JsonPropertyName("id")]
        public string Id { get; set; }

        /// <summary>
        /// Gets or sets the project name.
        /// </summary>
        [JsonPropertyName("name")]
        public string Name { get; set; }

        /// <summary>
        /// Gets or sets the project URL.
        /// </summary>
        [JsonPropertyName("url")]
        public string Url { get; set; }

        /// <summary>
        /// Gets or sets the project state.
        /// </summary>
        [JsonPropertyName("state")]
        public string State { get; set; }

        /// <summary>
        /// Gets or sets the project revision number.
        /// </summary>
        [JsonPropertyName("revision")]
        public int Revision { get; set; }

        /// <summary>
        /// Gets or sets the project visibility.
        /// </summary>
        [JsonPropertyName("visibility")]
        public string Visibility { get; set; }

        /// <summary>
        /// Gets or sets the last update time of the project.
        /// </summary>
        [JsonPropertyName("lastUpdateTime")]
        public DateTime LastUpdateTime { get; set; }

        /// <inheritdoc/>
        public override string ToString()
        {
            return $"{this.Id} - {this.Name}";
        }
    }

    /// <summary>
    /// Represents an identity (user or service) in Azure DevOps.
    /// </summary>
    public class Identity
    {
        /// <summary>
        /// Gets or sets the display name.
        /// </summary>
        [JsonPropertyName("displayName")]
        public string Name { get; set; }

        /// <summary>
        /// Gets or sets the URL of the identity.
        /// </summary>
        [JsonPropertyName("url")]
        public string Url { get; set; }

        /// <summary>
        /// Gets or sets the identity ID.
        /// </summary>
        [JsonPropertyName("id")]
        public string Id { get; set; }

        /// <summary>
        /// Gets or sets the unique name.
        /// </summary>
        [JsonPropertyName("uniqueName")]
        public string UniqueName { get; set; }

        /// <summary>
        /// Gets or sets the image URL.
        /// </summary>
        [JsonPropertyName("imageUrl")]
        public string ImageUrl { get; set; }

        /// <summary>
        /// Gets or sets the descriptor.
        /// </summary>
        [JsonPropertyName("descriptor")]
        public string Descriptor { get; set; }

        /// <inheritdoc/>
        public override string ToString()
        {
            return $"{this.Id} - {this.Name}";
        }
    }

    /// <summary>
    /// Represents build logs information.
    /// </summary>
    public class Logs
    {
        /// <summary>
        /// Gets or sets the log ID.
        /// </summary>
        [JsonPropertyName("id")]
        public int Id { get; set; }

        /// <summary>
        /// Gets or sets the log type.
        /// </summary>
        [JsonPropertyName("type")]
        public string Type { get; set; }

        /// <summary>
        /// Gets or sets the log URL.
        /// </summary>
        [JsonPropertyName("url")]
        public string Url { get; set; }

        /// <inheritdoc/>
        public override string ToString()
        {
            return this.Id.ToString();
        }
    }

    /// <summary>
    /// Represents repository information for a build.
    /// </summary>
    public class Repository
    {
        /// <summary>
        /// Gets or sets the repository ID.
        /// </summary>
        [JsonPropertyName("id")]
        public string Id { get; set; }

        /// <summary>
        /// Gets or sets the repository type.
        /// </summary>
        [JsonPropertyName("type")]
        public string Type { get; set; }

        /// <summary>
        /// Gets or sets the repository name.
        /// </summary>
        [JsonPropertyName("name")]
        public string Name { get; set; }

        /// <summary>
        /// Gets or sets the repository URL.
        /// </summary>
        [JsonPropertyName("url")]
        public string Url { get; set; }

        /// <summary>
        /// Gets or sets a value indicating whether the repository is cleaned before build.
        /// </summary>
        [JsonPropertyName("clean")]
        public bool? Clean { get; set; }

        /// <summary>
        /// Gets or sets a value indicating whether submodules are checked out.
        /// </summary>
        [JsonPropertyName("checkoutSubmodules")]
        public bool CheckoutSubmodules { get; set; }

        /// <inheritdoc/>
        public override string ToString()
        {
            return $"{this.Id} - {this.Name}";
        }
    }
}
