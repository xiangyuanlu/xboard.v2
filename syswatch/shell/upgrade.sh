#!/bin/sh
sh install.sh -u
tar -xzf /xbrother/app/upgrade.tgz -C /xbrother/app

rm -rf /xbrother/app/upgrade.tgz

# TODO: restore
cp -r /xbrother/app/xtemplate-bk/* /xbrother/app/xtemplate
rm -rf /xbrother/app/xtemplate-bk

mv /xbrother/app/xtemplate/xtsdb.json /xbrother/app/xboard/config/
mv /xbrother/app/xtemplate/oplog.db /xbrother/data/

sh /xbrother/app/install.sh -i