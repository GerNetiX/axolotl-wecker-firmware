"""Collect installed dependency license files for the exact build environment."""
from importlib import metadata
from pathlib import Path
import shutil
root = Path(__file__).resolve().parents[1]
target = root/'licenses/dependencies'
for distribution in metadata.distributions():
    name = distribution.metadata['Name']
    for relative in distribution.files or ():
        parts = [str(x).lower() for x in Path(str(relative)).parts]
        if 'licenses' not in parts and Path(str(relative)).name.lower() not in ('license', 'license.txt', 'license.md', 'copying', 'notice'):
            continue
        source = Path(distribution.locate_file(relative))
        if source.is_file() and source.suffix not in ('.py', '.pyc'):
            # Keep the distribution-specific relative path to preserve notices.
            destination = target/name/Path(str(relative)).name
            destination.parent.mkdir(parents=True, exist_ok=True)
            if destination.exists() and destination.read_bytes() != source.read_bytes():
                destination = destination.with_name(source.parent.name+'-'+source.name)
            shutil.copyfile(source, destination)
import json
(target/'VERSIONS.json').write_text(json.dumps({d.metadata['Name']:d.version for d in metadata.distributions()},indent=2,sort_keys=True)+'\n')
print('Collected dependency notices')
