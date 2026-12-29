set -eu
label(){
 convert -font DejaVu-Sans-Bold -pointsize "$2" -size "$3" -gravity West -background black -fill white "label:$4" -depth 8 gray:- > "$1.raw";
}
{
label title 46 1120x80 'RUGID   /   TOUGH                 1.03'
label header 98 1500x160 'Direct display test'
label sub 40 1580x80 'The active panel should change every second.'
label one 110 150x160 'A'
label two 110 150x160 'B'
label foot 32 1580x64 'PS4    /    VIDEO OUT                                      CPU TEST PATTERN'
} > labels.h
