set -eu
label(){
 convert -font DejaVu-Sans-Bold -pointsize "$2" -size "$3" -gravity West -background black -fill white "label:$4" -depth 8 gray:- > "$1.raw";
}
{
label title 46 1120x80 'RUGID   /   TOUGH                 1.04'
label header 98 1500x160 'GPU command test'
label sub 40 1580x80 'Next, watch for six moving colour bands.'
label one 110 150x160 'A'
label two 110 150x160 'B'
label foot 32 1580x64 'PS4    /    VIDEO OUT                                      CPU CONTROL'
} > labels.h
