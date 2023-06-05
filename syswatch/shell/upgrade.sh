#!/bin/sh

rm -rf /xbrother/app/xboard.v2 /xbrother/app/xweb /xbrother/app/syswatch /xbrother/app/xtemplate

tar -xzf /xbrother/app/upgrade.tgz -C /xbrother/app

rm -rf /xbrother/app/upgrade.tgz

# TODO: restore
cp -r /xbrother/app/xtemplate-bk/* /xbrother/app/xtemplate
rm -rf /xbrother/app/xtemplate-bk

mv /xbrother/app/xtemplate/xtsdb.json /xbrother/app/xboard/config/
mv /xbrother/app/xtemplate/oplog.db /xbrother/data/

if [ -e /dev/i2c-5 ]                                                                           
    then                                                                                                           
        bash /xbrother/app/install.sh -i
	else                      
       sh /xbrother/app/install.sh -i
fi
