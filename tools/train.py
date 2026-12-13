"""Fit a small bag-of-words intent classifier and export integer log odds."""
import collections
import math
from pathlib import Path

samples = {
    "mem": ["free memory", "available ram", "show heap", "remaining memory bytes"],
    "tasks": ["running tasks", "list processes", "which programs are running", "show scheduler"],
    "ls": ["list files", "show folders", "directory contents", "browse files"],
    "date": ["current time", "what date", "show clock", "today"],
    "monitor": ["system status", "check resources", "monitor cpu", "uptime health"],
    "help": ["list commands", "show help", "what commands", "usage"],
    "disk": ["file missing", "cannot save", "write failed", "disk error", "volume unavailable"],
    "link": ["network failure", "dns error", "no internet", "connection timeout", "ping failed"],
    "fault": ["page fault", "kernel panic", "crash exception", "debug fault"],
}
rows = [collections.Counter(" ".join(group).split()) for group in samples.values()]
vocab = sorted(set().union(*rows) - {"show", "list", "what", "are", "which"})
lines = ["enum { CLASSES = %d };" % len(rows),
         "static const char *const intents[]={" + ",".join(f'"{k}"' for k in samples) + "};",
         "static const struct {const char *token; signed char weight[CLASSES];} model[]={"]
for word in vocab:
    weights = [round(32 * math.log((row[word]+1)*len(vocab)/(sum(row.values())+len(vocab))))
               for row in rows]
    lines.append('{"%s",{%s}},' % (word, ",".join(map(str,weights))))
lines.append("};")
Path("build/model.h").write_text("\n".join(lines)+"\n")
