#!/usr/bin/env python3
"""sucmp.py <build dir A> <build dir B> : frames (-fstack-usage) of the conversion chain's functions in two firmware builds."""
import sys,glob,re,os
KEYS=["Application::runProcessing","runConversionPipeline","planStage","planPathTo(std","routeLineDrawing(const","Router::routeTile","TileRouter::route(",
      "PathWriter::out","PathWriter::add","PathStore::add","DrawingTimeEstimator::window","lineDrawingSet","frameStage","vectorStrokes","TileRouter::build","Router::split(",
      "ArduinoFileSystem::appendFile","ArduinoFileSystem::writeFile","FreeRtosTaskRunner::entry","Application::processEntry","LineWriter::flush","StrokeStore::flush","StrokeStore::add"]
def load(d):
    out={}
    for f in glob.glob(d+"/**/*.su",recursive=True):
        for l in open(f,errors="replace"):
            p=l.rstrip("\n").split("\t")
            if len(p)<3: continue
            name=p[0].split(":",3)[-1] if p[0].count(":")>=3 else p[0]
            line=":".join(p[0].split(":")[:2])
            for k in KEYS:
                if k in name and "lambda" not in name and "_M_" not in name:
                    out.setdefault(k,[]).append((int(p[1]),os.path.basename(line)))
    return out
a,b=load(sys.argv[1]),load(sys.argv[2])
for k in KEYS:
    fa=sorted(set(x[0] for x in a.get(k,[]))); fb=sorted(set(x[0] for x in b.get(k,[])))
    print("%-36s %-18s %-18s" % (k, fa, fb))
