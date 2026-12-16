# Thunder plugin review guidelines

This repository contains Thunder (WPEFramework) plugins.

## PQA review only with the `wontfix` label

Before you start the review, read this pull request's labels with the GitHub MCP server (get the pull
request; its details list the labels).

- **The pull request has the `wontfix` label:** for changes to plugin code (any file in a folder that
  contains `Module.h`), run the PluginQualityAdvisor (PQA) review in addition to the general review. Its
  steps are kept in rdkcentral/ThunderTools, not in this repository:
  1. Use the GitHub MCP server (`get_file_contents`) to read
     `PluginQualityAdvisor/skills/code-review/SKILL.md` from the public repository
     `rdkcentral/ThunderTools`, branch `development/pqa-rules-addition`.
  2. Read it completely and follow it exactly. It tells you how to load the PQA prompt and rules, how to
     review the plugin and how to write each PQA comment.
  3. If the file cannot be read, do not report any PQA findings. Say in the review overview that the
     PQA review steps could not be loaded from rdkcentral/ThunderTools.
- **The pull request does not have the `wontfix` label, or the labels cannot be read:** do only a
  general code review. Do not load the PQA review steps, prompt or rules, and do not mention PQA rules
  or rule IDs. Report any problem you find as a general comment.

## General comments

Review comments that are not PQA findings (general comments) must not start with `PQA` and must not
end their title with `(Plugin Quality Advisor)`.
