import { Line, mixins } from 'vue-chartjs';
import 'chartjs-plugin-streaming';
// 响应式属性
const { reactiveProp } = mixins;

export default {
  extends: Line,
  mixins: [reactiveProp],
  props: ['options'],
  // 组件挂载后执行初始化
  mounted () {
    // this.chartData is created in the mixin.
    // If you want to pass options please create a local options object
    this.renderChart(this.chartData, this.options)
  }
}