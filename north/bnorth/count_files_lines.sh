#!/bin/bash

directory="$1"

if [ -z "$directory" ]; then
   echo "Usage: ./count_files_lines.sh <directory>"
   exit 1
fi

file_count=$(find "$directory" -type f | wc -l )
total_lines=$(find "$directory" -type f -exec cat {} + | wc -l)

echo "Number of lines in $directory: $file_count"
echo "Total lines in file under $directory: $total_lines"