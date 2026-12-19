package io.github.roiarthurb.orbital

import android.app.job.JobInfo
import android.app.job.JobParameters
import android.app.job.JobScheduler
import android.app.job.JobService
import android.content.ComponentName
import android.content.Context
import android.provider.CalendarContract

class SyncJob : JobService() {
    override fun onStartJob(params: JobParameters): Boolean {
        Thread {
            Sync.run(applicationContext)
            if (params.jobId == ID_CHANGE) scheduleChangeTrigger(applicationContext)
            jobFinished(params, false)
        }.start()
        return true
    }

    override fun onStopJob(params: JobParameters) = false

    companion object {
        private const val ID_PERIODIC = 1
        private const val ID_CHANGE = 2

        fun schedule(context: Context) {
            val js = context.getSystemService(JobScheduler::class.java)
            val cn = ComponentName(context, SyncJob::class.java)
            if (js.getPendingJob(ID_PERIODIC) == null) {
                js.schedule(
                    JobInfo.Builder(ID_PERIODIC, cn)
                        .setPeriodic(30 * 60_000L, 10 * 60_000L)
                        .setPersisted(true)
                        .build()
                )
            }
            scheduleChangeTrigger(context)
        }

        fun scheduleChangeTrigger(context: Context) {
            val js = context.getSystemService(JobScheduler::class.java)
            js.schedule(
                JobInfo.Builder(ID_CHANGE, ComponentName(context, SyncJob::class.java))
                    .addTriggerContentUri(
                        JobInfo.TriggerContentUri(
                            CalendarContract.CONTENT_URI,
                            JobInfo.TriggerContentUri.FLAG_NOTIFY_FOR_DESCENDANTS,
                        )
                    )
                    .setTriggerContentUpdateDelay(10_000L)
                    .setTriggerContentMaxDelay(60_000L)
                    .build()
            )
        }
    }
}
