#!/usr/bin/env python
# -*- coding: utf-8 -*-

"""
@brief config_ui/groups xml转json
@author  wanghe
@data    2014-08-05 
"""

import os
import sys
import json
import codecs
# cur_path = os.path.abspath(os.path.dirname(__file__))
# lib_path = cur_path + '/../'
# sys.path.insert(0, lib_path)


try:
    import xml.etree.cElementTree as ET
except ImportError:
    import xml.etree.ElementTree as ET


def get_config_ui(template_dir, convert_cb=True):
    """
    将config_ui.xml解析为json字符串
    @param convert_cb:
    @return:
    """
    ConfigFile = os.path.join(template_dir, 'config_ui.xml')
    groups = []
    params = []
    dialogs = []
    tree = ET.ElementTree(file = ConfigFile)
    root = tree.getroot()
    elemList = root.getchildren()
    for elem in elemList:
        group_id = elem.attrib['id']
        group_title = elem.attrib['title']
        for elemDialog in elem.getchildren():
            dialog_id = elemDialog.attrib['id']
            dialog_title = elemDialog.attrib['title']
            dialog_group = elemDialog.attrib['group']
            for elemParam in elemDialog.getchildren():
                key = elemParam.attrib['key']
                value = elemParam.attrib['value']
                default = elemParam.attrib['default']
                title = elemParam.attrib['title']
                value_type = elemParam.attrib['value_type']
                validate = elemParam.attrib['validate']
                validate_info = elemParam.attrib['validate_info']
                encrypt = elemParam.attrib['encrypt']
                mandatory = elemParam.attrib['mandatory']
                tip = elemParam.attrib['tip']
                public = elemParam.attrib['public']
                param={
                    "key":key,
                    "value":value,
                    "default":default,
                    "title":title,
                    "value_type":value_type,
                    "validate":validate,
                    "validate_info":validate_info,
                    "encrypt":encrypt,
                    "mandatory":mandatory,
                    "tip":tip,
                    "public":public,
                }
                params.append(param)
            dialog={
                "id":dialog_id,
                "title":dialog_title,
                "group":dialog_group,
                "params":params,
            }
            dialogs.append(dialog)
            params = []
            #初始化
        group = {
            "id":group_id,
            "title":group_title,
            "dialogs":dialogs,
        }
        groups.append(group)
        dialogs = []
        #初始化
    data ={
        "version":"1.0",
        "groups":groups,
    }
    return data

def _data_to_list(parent_id,tmp_id,name,value,level,s_list):
    data = {
                "parent_id":parent_id,
                "id":tmp_id,
                "name":name,
                "value":value,
                "level":level,
            }
    s_list.append(data)

def get_template_groups(template_dir):
    """
    @brief	取所有组
    @details
    @author	yangyun
    @data 2014-07-11
    """
    s_list = []
    file_path = os.path.join(template_dir, 'groups.xml')

    tree = ET.ElementTree(file = file_path)
    root = tree.getroot()
    elemList = root.getchildren()
    for elem in elemList:
        #找到指定标签
        tmp_id = elem.attrib['id']
        parent_id = ""
        name = elem.attrib['name']
        value = elem.attrib['value']
        level = elem.attrib['level']
        _data_to_list(parent_id,tmp_id,name,value,level,s_list)
        for subnode1 in elem.getchildren():
            tmp_id = subnode1.attrib['id']
            end_index = tmp_id.rfind(".")
            parent_id = tmp_id[0:end_index]
            name = subnode1.attrib['name']
            value = subnode1.attrib['value']
            level = subnode1.attrib['level']
            _data_to_list(parent_id,tmp_id,name,value,level,s_list)
            for subnode2 in subnode1.getchildren():
                tmp_id = subnode2.attrib['id']
                end_index = tmp_id.rfind(".")
                parent_id = tmp_id[0:end_index]
                name = subnode2.attrib['name']
                value = subnode2.attrib['value']
                level = subnode2.attrib['level']
                _data_to_list(parent_id,tmp_id,name,value,level,s_list)
                for subnode3 in subnode2.getchildren():
                    tmp_id = subnode3.attrib['id']
                    end_index = tmp_id.rfind(".")
                    parent_id = tmp_id[0:end_index]
                    name = subnode3.attrib['name']
                    value = subnode3.attrib['value']
                    level = subnode3.attrib['level']
                    _data_to_list(parent_id,tmp_id,name,value,level,s_list)
                    for subnode4 in subnode3.getchildren():
                        tmp_id = subnode4.attrib['id']
                        end_index = tmp_id.rfind(".")
                        parent_id = tmp_id[0:end_index]
                        name = subnode4.attrib['name']
                        value = subnode4.attrib['value']
                        level = subnode4.attrib['level']
                        _data_to_list(parent_id,tmp_id,name,value,level,s_list)
                        for subnode5 in subnode4.getchildren():
                            tmp_id = subnode5.attrib['id']
                            end_index = tmp_id.rfind(".")
                            parent_id = tmp_id[0:end_index]
                            name = subnode5.attrib['name']
                            value = subnode5.attrib['value']
                            level = subnode5.attrib['level']
                            _data_to_list(parent_id,tmp_id,name,value,level,s_list)
                            for subnode6 in subnode5.getchildren():
                                tmp_id = subnode6.attrib['id']
                                end_index = tmp_id.rfind(".")
                                parent_id = tmp_id[0:end_index]
                                name = subnode6.attrib['name']
                                value = subnode6.attrib['value']
                                level = subnode6.attrib['level']
                                _data_to_list(parent_id,tmp_id,name,value,level,s_list)
    return s_list


class Xml2Json(object):
    
    def configXml2Json(self, template_path, out_file, zh_cn=False):
        ret = get_config_ui(template_path, False)
        if zh_cn:
            sg = json.dumps(ret, ensure_ascii=False, sort_keys=True, indent=1, separators=(',', ': '))
        else:
            sg = json.dumps(ret, sort_keys=True, indent=1, separators=(',', ': '))
        with codecs.open(out_file, mode="w", encoding='utf-8') as fd:
            fd.write(sg)
            
    def groupXml2Json(self, template_path, out_file, zh_cn=False):
        ret = get_template_groups(template_path)
        if zh_cn:
            sg = json.dumps(ret, ensure_ascii=False, sort_keys=True, indent=1, separators=(',', ': '))
        else:
            sg = json.dumps(ret, sort_keys=True, indent=1, separators=(',', ': '))
        with codecs.open(out_file, mode="w", encoding='utf-8') as fd:
            fd.write(sg)
        
if __name__ == '__main__':
    ins = Xml2Json()
    zh_cn = False

    template_dir = os.path.dirname(__file__)
    out_file = os.path.join(template_dir, 'config_ui.json')
    ins.configXml2Json(template_dir, out_file, zh_cn)
    #out_file = os.path.join(template_dir, 'groups.json')
    #ins.groupXml2Json(template_dir, out_file, zh_cn)
        
