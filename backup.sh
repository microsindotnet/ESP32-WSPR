#!/bin/bash

PROJECTFOLDER=$(basename "$PWD")
ARCHIVE=$PROJECTFOLDER.zip
ARCHIVEFOLDER=$HOME/\!MyDoc/floppi/ESP32/$PROJECTFOLDER

if ! [ -d $ARCHIVEFOLDER ]
then
    mkdir -p $ARCHIVEFOLDER
fi

cd ..

echo $PROJECTFOLDER'/build/*' > ./$PROJECTFOLDER/excludezip.txt
zip -r $ARCHIVE $PROJECTFOLDER -x@./$PROJECTFOLDER/excludezip.txt

#zip -r $ARCHIVE $PROJECTFOLDER -x "**/app-spotter/binaries/*"
mv $ARCHIVE $ARCHIVEFOLDER
autoname --pattern:YYMMDDhhmmss $ARCHIVEFOLDER/$ARCHIVE
cd $PROJECTFOLDER
