// 取自 require('fs')
const fs = require('fs');
// 对象或文件的访问路径
const path = require('path');


// err 表示误差，data 表示数据
fs.readFile(path.resolve(__dirname,'..','..','tools','odrive','enums.py'), 'utf8', function(err, data) {
    if (err) throw err;
    // 枚举字符串
    let enumsString = data;
    // 按行拆分得到的Python枚举文件内容
    let lines = enumsString.split(process.platform == 'win32' ? '\r\n' : '\n');
    // 写入JSON的枚举名到整数值的映射
    let enums = {};
    // 行
    for (const line of lines) {
        if (line != '' && line[0] != '#') {
            // 枚举成员名
            let name;
            // 等号右侧的数值文本
            let value;
            name = line.split('=')[0];
            value = line.split('=')[1];
            enums[name.trim()] = parseInt(value.trim());
        }
    }
    // 误差
    fs.writeFile(path.resolve(__dirname, '../src/assets/odriveEnums.json'), JSON.stringify(enums, null, 4), function(err) {
        if (err) throw err;
    });
    console.log('Wrote ODrive enums to GUI/src/assets/odriveEnums.json');
});
