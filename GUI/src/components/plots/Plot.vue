<template>
  <div class="card plot">
    <div class="plot-header">
      <button class="close-button" @click="deletePlot">X</button>
      <button class="close-button" @click="exportCSV">Export</button>
      <button class="close-button" @click="$emit('add-var', name)">+</button>
    </div>
    <line-chart v-if="loaded" :chart-data="datacollection" :options="dataOptions"></line-chart>
  </div>
</template>

<script>
import LineChart from "./LineChart.js";
import { saveAs } from "file-saver";

export default {
  components: {
    LineChart,
  },
  props: ["name", "plot", "dashID"],
  // 返回组件实例的初始状态
  data() {
    return {
      // 采样数据集合
      datacollection: null,
      // 时间启动
      timeStart: null,
      // 已加载
      loaded: false,
      // 数据选项
      dataOptions: {
        animation: {
          duration: 0, // general animation time
        },
        events: [],
        hover: {
          animationDuration: 0, // duration of animations when hovering an item
        },
        responsiveAnimationDuration: 0, // animation duration after a resize
        elements: {
          point: {
            radius: 0,
          },
          line: {
            //  borderColor: "rbga(0,0,0,0)",
            fill: false,
            borderWidth: 0,
            tension: 0,
          },
        },
        responsive: true,
        maintainAspectRatio: false,
      },
    };
  },
  // 组件挂载后执行初始化
  mounted() {
    this.timeStart = Date.now();
    //this.initData(); //set label for dataset and color
    this.cyclicUpdate = setInterval(() => this.fillData(), 50);
  },
  // 组件销毁前清理资源
  beforeDestroy() {
    clearInterval(this.cyclicUpdate);
  },
  methods: {
    // 填充数据
    fillData() {
      // 是否收到新采样数据
      let newData = {
        labels: this.$store.state.propSamples["time"],
        datasets: [],
      };
      // 绘制变量
      for (const plotVar of this.plot.vars) {
        // 新路径
        let newPath = plotVar.path.split(".");
        newPath.splice(0, 1);
        newPath = newPath.join(".");
        newData.datasets.push({
          label: newPath,
          borderColor: plotVar.color, //"rgba(0,0,0,0)",
          data: this.$store.state.propSamples[newPath],
        });
      }
      this.datacollection = newData;
      this.loaded = true;
    },
    // 初始化数据
    initData() {
      this.datacollection = {
        labels: [0],
        datasets: [
          {
            label: "Sine wave",
            backgroundColor: "rgba(0,0,0,0)", //"#f87979",
            data: [0],
          },
        ],
      };
    },
    // 删除绘制
    deletePlot: function () {
      // commit a mutation in the store with the relevant information
      this.$store.commit("removePlotFromDash", {
        dashID: this.dashID,
        plotID: this.name,
      });
    },
    // 导出CSV
    exportCSV: function () {
      // make a sensible data structure
      // CSV数据
      let csvData = {};
      csvData["time"] = this.$store.state.propSamples["time"];
      // 数据集
      for (const dataset of this.datacollection.datasets) {
        csvData[dataset.label] = dataset.data;
      }
      // CSV字符串
      let csvString = "";
      // 数据键列表
      let dataKeys = Object.keys(csvData);
      // turn data structure into a string that's suitable for exporting
      // 标签
      for (const label of dataKeys) {
        csvString += label;
        if (label != dataKeys.slice(-1)) {
          csvString += ",";
        } else {
          csvString += "\n";
        }
      }
      // 索引
      for (let idx = 0; idx < csvData["time"].length; idx = idx + 1) {
        // 标签
        for (const label of dataKeys) {
          csvString += csvData[label][idx];
          if (label != dataKeys.slice(-1)) {
            csvString += ",";
          } else {
            csvString += "\n";
          }
        }
      }
      // 二进制数据
      var blob = new Blob([csvString], { type: "text/plain;charset=utf-8" });
      saveAs(blob, "plot.csv");

      console.log("exporting plot");
    },
  },
};
</script>

<style scoped>
div {
  position: relative;
}

.plot {
  z-index: 0;
}

.plot-header {
  display: flex;
}

.plotname {
  flex-grow: 10;
  margin: auto 0;
}

.delete {
  font-weight: bold;
  cursor: pointer;
  padding: 0 5px;
  margin-right: 10px;
  border: 1px solid black;
}

.add-var {
  font-weight: bold;
  cursor: pointer;
  padding: 0 5px;
  margin-right: 10px;
  border: 1px solid black;
}
</style>