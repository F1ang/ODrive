// general utilities for use in the GUI

// given an object and a test function, return a new object where only
// the values where test(value) == true are kept, as well as the parents
// of those objects. Nested non-matching children are set to {}
// ex: obj = {parent: {child1: {child2: "hello"}, child1a: {child2a: "world"}}}, test = ((o) => o == "hello"),
// filterBy(obj, test) -> {parent: {child1: {child2: "hello"}, child1a: {}}}

// 滤波By，obj 表示对象，test 表示测试
export let filterBy = (obj, test) => {
    // 返回对象
    let retobj = {};
    // key 表示键，val 表示数值
    Object.entries(obj).forEach(([key, val]) => {
        if (test(val)) {
            retobj[key] = val;
        }
        else if (typeof val == 'object' && val != null) {
            retobj[key] = filterBy(val, test);
        }
    })
    return retobj;
}

// given an object and test function, delete values where test(val) == true
// modifies obj in place
// 删除By，obj 表示对象，test 表示测试
export let deleteBy = (obj, test) => {
    // 键
    Object.keys(obj).forEach((key) => {
        if (typeof obj[key] == 'object' && obj[key] != null) {
            deleteBy(obj[key], test);
        }
        if (test(obj[key])) {
            delete obj[key];
        }
    })
}

// sets up a timeout to wait for fun() to evaluate to true;
// fun must return {done: boolean, data: <whatever>}
// 等待对应，fun 表示用于判断等待是否结束的函数
export let waitFor = (fun) => {
    // 解析请求或完成异步操作
    return new Promise(resolve => {
        // 检查
        let check = () => {
            // 结果
            let res = fun();
            if (res.done) {
                resolve(res.data);
            }
            else {
                setTimeout(check,100);
            }
        }
        check();
    });
}

// utility function to allow time for things to happen
// async wait
// 等待，time 表示时间
export let wait = (time) => {
    // 解析请求或完成异步操作
    return new Promise(resolve => {
        setTimeout(() => resolve(), time);
    });
}

// 路径列表从树，tree 表示树
export let pathsFromTree = (tree) => {
    // 扁平路径
    let flatpaths = [];
    // 对象或文件的访问路径
    let path = [];
    // 路径从树，tree 表示树
    let pathFromTree = (tree) => {
        // 键
        for (const key of Object.keys(tree)) {
            path.push(key);
            if (tree[key] != null && typeof tree[key] == "object") {
              pathFromTree(tree[key]);
            }
            else {
              flatpaths.push(path.join('.'));
            }
            path.pop();
        }
    }
    // array path
    pathFromTree(tree);
    return flatpaths;
}

// 将数值格式化为界面显示文本，val 表示数值
export let numberDisplay = (val) => {
    // if a number can be represented with 3 decimals, return it in that form
    // otherwise, return scientific notation
    // 返回值数值
    let retVal = '';
    try {
        retVal = parseFloat(val).toFixed(3);
        if (retVal == '0.000' && val != 0 || retVal.length > 7) {
            retVal = parseFloat(val).toExponential(3);
        }
    // 错误
    } catch (error) {
        console.log(error);
    }
    return retVal;
}