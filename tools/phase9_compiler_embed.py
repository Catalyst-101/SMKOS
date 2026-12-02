"""Package actual cross-compiler disassembly as guest read-only lab data."""
from pathlib import Path
import re
import subprocess
import sys

object_path=Path(sys.argv[1])
header_path=Path(sys.argv[2])
listing=subprocess.run([sys.argv[3],"-d",str(object_path)],
                       check=True,capture_output=True,text=True).stdout.splitlines()
examples={
    "lab_arithmetic":"return (a+b)*3-b;",
    "lab_loop":"for (i=0; i<count; ++i) sum+=i;",
    "lab_condition":"return a>b ? a-b : b-a;",
    "lab_array_pointer":"sum += values[i];",
    "lab_structure":"return pair.x+pair.y;",
    "lab_call":"call arithmetic and condition;",
    "lab_recursion":"return n*factorial(n-1);",
}
sections=[]
for name,source in examples.items():
    marker=re.compile(rf"^[0-9a-f]+ <{re.escape(name)}>:$")
    matches=[i for i,line in enumerate(listing) if marker.search(line)]
    if len(matches)!=1:raise RuntimeError(f"missing GNU object function {name}")
    body=[]
    for line in listing[matches[0]+1:]:
        if not line.strip():break
        if re.match(r"^\s*[0-9a-f]+:\s+[0-9a-f]{8}\s",line):
            body.append(line.strip())
        if len(body)==6:break
    if not body:raise RuntimeError(f"no instructions for {name}")
    sections.append((name,source,body))
with header_path.open("w",encoding="ascii",newline="\n") as output:
    output.write("/* Generated from the actual GNU RV32 cross-compiler object. */\n")
    output.write("static const char *const phase9_compiler_lines[]={\n")
    for name,source,body in sections:
        for line in [f"C {name}: {source}", *body]:
            escaped=line.replace("\\","\\\\").replace('"','\\"')
            output.write(f'    "{escaped}",\n')
    output.write("};\n")
