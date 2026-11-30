JOB = paper_reproductor_audio

.PHONY: all pdf clean

all: pdf

pdf: main.tex referencias.bib
	latexmk -pdf -interaction=nonstopmode -halt-on-error -jobname=$(JOB) main.tex

clean:
	latexmk -c -jobname=$(JOB) main.tex
	rm -f $(JOB).bbl $(JOB).run.xml
