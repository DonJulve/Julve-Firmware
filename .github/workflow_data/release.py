import json
import os

if __name__ == "__main__":
    with open(os.environ["GITHUB_EVENT_PATH"], "r") as f:
        event = json.load(f)

    version_tag = event["release"]["tag_name"]
    repo = event["repository"]["full_name"]
    notes_body = (event["release"].get("body") or "").strip()
    if not notes_body:
        notes_body = f"Julve CFW release `{version_tag}`."

    notes_path = ".github/workflow_data/release.md"
    with open(notes_path, "r") as f:
        template = f.read()

    notes = template.format(
        VERSION_TAG=version_tag,
        REPO=repo,
        NOTES=notes_body,
    )
    with open(notes_path, "w") as f:
        f.write(notes)
